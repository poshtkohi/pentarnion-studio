#include "pde_flux/solver.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <numeric>
#include <vector>

namespace penta::pde_flux {
namespace {

using Clock = std::chrono::steady_clock;
constexpr std::size_t maximumCells = 1'000'000;
constexpr std::size_t maximumWidth = 128;
constexpr double missingFlux = std::numeric_limits<double>::quiet_NaN();

double checkedValue(long double value, const char* message) {
    if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<double>::max())
        throw Error(message);
    return static_cast<double>(value);
}

// Monotonized central limiter. Components are compared in their declared real
// coordinate system. This does not require ordering the algebra's elements.
long double limitedSlope(double previous, double center, double next) {
    const long double left = static_cast<long double>(center) - previous;
    const long double right = static_cast<long double>(next) - center;
    if (left == 0 || right == 0 || std::signbit(left) != std::signbit(right)) return 0;
    const long double magnitude = std::min({2 * std::abs(left), 2 * std::abs(right),
                                            std::abs(left / 2 + right / 2)});
    return std::copysign(magnitude, left);
}

void checkDeadline(const Settings& settings, Clock::time_point started) {
    if (settings.cancellation && settings.cancellation->load(std::memory_order_relaxed))
        throw Error("Finite-volume integration cancelled.", true);
    if (std::chrono::duration<double>(Clock::now() - started).count() > settings.maxSeconds)
        throw Error("Finite-volume integration exceeded its wall-time limit.");
}

void charge(std::uint64_t work, const Settings& settings, Result& result) {
    if (work > settings.maxWork - result.work)
        throw Error("Finite-volume integration exceeded its coordinate-work limit.");
    if (settings.chargeWork) settings.chargeWork(work);
    result.work += work;
}

class Workspace {
public:
    Workspace(std::span<const double> faces, std::size_t width, const Settings& settings,
              const Flux& flux, Clock::time_point started, Result& result)
        : faces_(faces), cells_(faces.size() - 1), width_(width), settings_(settings),
          flux_(flux), started_(started), result_(result),
          numericalFlux_(cells_ * width_), slopes_(settings.order == 2 ? cells_ * width_ : 0),
          leftState_(width_), rightState_(width_), leftFlux_(width_), rightFlux_(width_) {}

    void advance(std::span<const double> state, std::span<double> next, double time,
                 long double dtOverSpacing, std::span<const double> initialStage = {}) {
        // Account for the face reconstructions, physical and numerical fluxes,
        // and update on every stage. The caller may also budget callback work.
        charge((settings_.order == 2 ? 6 : 5) * state.size(), settings_, result_);
        if (settings_.order == 2) reconstructSlopes(state);
        for (std::size_t face = 0; face < cells_; ++face) evaluateFace(state, face, time);
        for (std::size_t cell = 0; cell < cells_; ++cell) {
            const auto rightFace = (cell + 1) % cells_;
            for (std::size_t k = 0; k < width_; ++k) {
                const auto index = cell * width_ + k;
                const long double fluxDifference = static_cast<long double>(numericalFlux_[index]) -
                    numericalFlux_[rightFace * width_ + k];
                const long double advanced = fluxDifference == 0 ? state[index] :
                    state[index] + dtOverSpacing * fluxDifference;
                // SSPRK(2,2): the second Euler update is averaged with U^n.
                const long double updated = initialStage.empty() ? advanced :
                    initialStage[index] / 2.0L + advanced / 2;
                next[index] = checkedValue(updated, "Finite-volume update produced a nonfinite state.");
            }
        }
    }

private:
    void reconstructSlopes(std::span<const double> state) {
        for (std::size_t cell = 0; cell < cells_; ++cell) {
            if (cell % 256 == 0) checkDeadline(settings_, started_);
            const auto previous = (cell + cells_ - 1) % cells_;
            const auto next = (cell + 1) % cells_;
            for (std::size_t k = 0; k < width_; ++k) {
                const auto index = cell * width_ + k;
                slopes_[index] = limitedSlope(state[previous * width_ + k], state[index],
                                              state[next * width_ + k]);
            }
        }
    }

    void evaluateFace(std::span<const double> state, std::size_t face, double time) {
        const auto left = (face + cells_ - 1) % cells_;
        const auto leftOffset = left * width_, rightOffset = face * width_;
        std::span<const double> uLeft = state.subspan(leftOffset, width_);
        std::span<const double> uRight = state.subspan(rightOffset, width_);
        if (settings_.order == 2) {
            for (std::size_t k = 0; k < width_; ++k) {
                leftState_[k] = checkedValue(uLeft[k] + slopes_[leftOffset + k] / 2,
                                            "Finite-volume left reconstruction overflowed.");
                rightState_[k] = checkedValue(uRight[k] - slopes_[rightOffset + k] / 2,
                                             "Finite-volume right reconstruction overflowed.");
            }
            uLeft = leftState_;
            uRight = rightState_;
        }
        physicalFlux(uLeft, leftFlux_, time, faces_[face]);
        physicalFlux(uRight, rightFlux_, time, faces_[face]);
        for (std::size_t k = 0; k < width_; ++k) {
            const long double jump = static_cast<long double>(uRight[k]) - uLeft[k];
            const long double average = leftFlux_[k] / 2.0L + rightFlux_[k] / 2.0L;
            numericalFlux_[rightOffset + k] = checkedValue(average - settings_.speed / 2.0L * jump,
                                                           "Rusanov face flux overflowed.");
        }
    }

    void physicalFlux(std::span<const double> state, std::vector<double>& output,
                      double time, double facePosition) {
        checkDeadline(settings_, started_);
        std::fill(output.begin(), output.end(), missingFlux);
        flux_(time, facePosition, 1.0, state, output);
        ++result_.fluxEvaluations;
        if (std::ranges::any_of(output, [](double value) { return !std::isfinite(value); }))
            throw Error("The native flux must return a finite value for every conserved coefficient.");
    }

    std::span<const double> faces_;
    std::size_t cells_, width_;
    const Settings& settings_;
    const Flux& flux_;
    Clock::time_point started_;
    Result& result_;
    std::vector<double> numericalFlux_;
    std::vector<long double> slopes_;
    std::vector<double> leftState_, rightState_, leftFlux_, rightFlux_;
};

class Workspace2 {
public:
    Workspace2(std::span<const double> xFaces, std::span<const double> yFaces, std::size_t width,
               const Settings& settings, const Flux2& flux, const std::array<double, 2>& speeds,
               Clock::time_point started, Result& result)
        : xFaces_(xFaces), yFaces_(yFaces), nx_(xFaces.size() - 1), ny_(yFaces.size() - 1),
          width_(width), settings_(settings), flux_(flux), speeds_(speeds), started_(started),
          result_(result), xCenters_(nx_), yCenters_(ny_), xFlux_(nx_ * ny_ * width_),
          yFlux_(nx_ * ny_ * width_), slopes_(settings.order == 2 ? nx_ * ny_ * width_ : 0),
          leftState_(width_), rightState_(width_), leftFlux_(width_), rightFlux_(width_) {
        for (std::size_t x = 0; x < nx_; ++x) xCenters_[x] = std::midpoint(xFaces_[x], xFaces_[x + 1]);
        for (std::size_t y = 0; y < ny_; ++y) yCenters_[y] = std::midpoint(yFaces_[y], yFaces_[y + 1]);
    }

    void advance(std::span<const double> state, std::span<double> next, double time,
                 long double dtOverDx, long double dtOverDy,
                 std::span<const double> initialStage = {}) {
        charge((settings_.order == 2 ? 11 : 9) * state.size(), settings_, result_);
        evaluateFaces<0>(state, time, xFlux_);
        evaluateFaces<1>(state, time, yFlux_);
        // Both flux divergences update the same stage state.
        for (std::size_t y = 0; y < ny_; ++y) {
            for (std::size_t x = 0; x < nx_; ++x) {
                const auto cell = y * nx_ + x;
                checkpoint(cell);
                const auto right = nextCell<0>(x, y, cell) * width_;
                const auto above = nextCell<1>(x, y, cell) * width_;
                for (std::size_t k = 0; k < width_; ++k) {
                    const auto index = cell * width_ + k;
                    const long double xDifference = static_cast<long double>(xFlux_[index]) - xFlux_[right + k];
                    const long double yDifference = static_cast<long double>(yFlux_[index]) - yFlux_[above + k];
                    long double advanced = state[index];
                    if (xDifference != 0) advanced += dtOverDx * xDifference;
                    if (yDifference != 0) advanced += dtOverDy * yDifference;
                    const auto updated = initialStage.empty() ? advanced :
                        initialStage[index] / 2.0L + advanced / 2.0L;
                    next[index] = checkedValue(updated, "Finite-volume update produced a nonfinite state.");
                }
            }
        }
    }

private:
    template<unsigned Axis>
    std::size_t previousCell(std::size_t x, std::size_t y, std::size_t cell) const {
        if constexpr (Axis == 0) return x > 0 ? cell - 1 : cell + nx_ - 1;
        else return y > 0 ? cell - nx_ : cell + (ny_ - 1) * nx_;
    }

    template<unsigned Axis>
    std::size_t nextCell(std::size_t x, std::size_t y, std::size_t cell) const {
        if constexpr (Axis == 0) return x + 1 < nx_ ? cell + 1 : cell - (nx_ - 1);
        else return y + 1 < ny_ ? cell + nx_ : x;
    }

    void checkpoint(std::size_t cell) const {
        if (cell % 256 == 0) checkDeadline(settings_, started_);
    }

    template<unsigned Axis>
    void reconstructSlopes(std::span<const double> state) {
        for (std::size_t y = 0; y < ny_; ++y) {
            for (std::size_t x = 0; x < nx_; ++x) {
                const auto cell = y * nx_ + x;
                checkpoint(cell);
                const auto previous = previousCell<Axis>(x, y, cell) * width_;
                const auto next = nextCell<Axis>(x, y, cell) * width_;
                for (std::size_t k = 0; k < width_; ++k) {
                    const auto index = cell * width_ + k;
                    slopes_[index] = limitedSlope(state[previous + k], state[index], state[next + k]);
                }
            }
        }
    }

    template<unsigned Axis>
    void evaluateFaces(std::span<const double> state, double time, std::span<double> numericalFlux) {
        if (settings_.order == 2) reconstructSlopes<Axis>(state);
        for (std::size_t y = 0; y < ny_; ++y) {
            for (std::size_t x = 0; x < nx_; ++x) {
                const auto cell = y * nx_ + x;
                checkpoint(cell);
                const auto leftOffset = previousCell<Axis>(x, y, cell) * width_;
                const auto rightOffset = cell * width_;
                auto uLeft = state.subspan(leftOffset, width_);
                auto uRight = state.subspan(rightOffset, width_);
                if (settings_.order == 2) {
                    for (std::size_t k = 0; k < width_; ++k) {
                        leftState_[k] = checkedValue(uLeft[k] + slopes_[leftOffset + k] / 2,
                                                    "Finite-volume reconstruction overflowed.");
                        rightState_[k] = checkedValue(uRight[k] - slopes_[rightOffset + k] / 2,
                                                     "Finite-volume reconstruction overflowed.");
                    }
                    uLeft = leftState_;
                    uRight = rightState_;
                }
                const double px = Axis == 0 ? xFaces_[x] : xCenters_[x];
                const double py = Axis == 0 ? yCenters_[y] : yFaces_[y];
                physicalFlux<Axis>(uLeft, leftFlux_, time, px, py);
                // Identical states and the same face have one physical flux.
                // Compare representations to distinguish the two signed zeros.
                if (std::memcmp(uLeft.data(), uRight.data(), uLeft.size_bytes()) == 0) {
                    std::ranges::copy(leftFlux_, numericalFlux.subspan(rightOffset, width_).begin());
                    continue;
                }
                physicalFlux<Axis>(uRight, rightFlux_, time, px, py);
                for (std::size_t k = 0; k < width_; ++k) {
                    const long double jump = static_cast<long double>(uRight[k]) - uLeft[k];
                    const long double average = leftFlux_[k] / 2.0L + rightFlux_[k] / 2.0L;
                    numericalFlux[rightOffset + k] =
                        checkedValue(average - speeds_[Axis] / 2.0L * jump, "Rusanov face flux overflowed.");
                }
            }
        }
    }

    template<unsigned Axis>
    void physicalFlux(std::span<const double> state, std::span<double> output,
                      double time, double x, double y) {
        std::ranges::fill(output, missingFlux);
        flux_(time, x, y, Axis == 0 ? 1.0 : 0.0, Axis == 1 ? 1.0 : 0.0, state, output);
        ++result_.fluxEvaluations;
        if (std::ranges::any_of(output, [](double value) { return !std::isfinite(value); }))
            throw Error("The native flux must return a finite value for every conserved coefficient.");
    }

    std::span<const double> xFaces_, yFaces_;
    std::size_t nx_, ny_, width_;
    const Settings& settings_;
    const Flux2& flux_;
    std::array<double, 2> speeds_;
    Clock::time_point started_;
    Result& result_;
    std::vector<double> xCenters_, yCenters_, xFlux_, yFlux_;
    std::vector<long double> slopes_;
    std::vector<double> leftState_, rightState_, leftFlux_, rightFlux_;
};

void collectIntegrals(std::span<const double> state, std::span<long double> signedSums,
                      std::span<long double> absoluteSums = {}) {
    std::ranges::fill(signedSums, 0.0L);
    for (std::size_t offset = 0; offset < state.size(); offset += signedSums.size()) {
        for (std::size_t k = 0; k < signedSums.size(); ++k) {
            signedSums[k] += state[offset + k];
            if (!absoluteSums.empty()) absoluteSums[k] += std::abs(state[offset + k]);
        }
    }
}

double nextTime(double time, double target, long double maximumStep) {
    const long double remaining = static_cast<long double>(target) - time;
    // Repeated addition can leave only rounding error at an output time.
    // Permit a roundoff-sized extension of the last CFL step instead of
    // inserting a nearly zero step. The tolerance is capped relative to dt.
    const long double tolerance = std::min(maximumStep * 1e-12L,
        32.0L * std::numeric_limits<double>::epsilon() *
            std::max(std::abs(static_cast<long double>(time)), std::abs(static_cast<long double>(target))));
    if (remaining <= maximumStep || remaining - maximumStep <= tolerance) return target;
    double next = static_cast<double>(static_cast<long double>(time) + maximumStep);
    if (static_cast<long double>(next) - time > maximumStep) next = std::nextafter(next, time);
    if (next <= time) throw Error("The CFL step is too small to advance the current time.");
    return next;
}

} // namespace

double uniformSpacing(std::span<const double> faces) {
    if (faces.size() < 3 || faces.size() > maximumCells + 1)
        throw Error("A periodic 1D finite-volume grid requires 2 to 1,000,000 cells and both boundary faces.");
    if (std::ranges::any_of(faces, [](double x) { return !std::isfinite(x); }))
        throw Error("Finite-volume grid faces must be finite.");
    const long double spacing =
        (static_cast<long double>(faces.back()) - faces.front()) / (faces.size() - 1);
    const double dx = checkedValue(spacing, "Finite-volume grid spacing is outside the real range.");
    if (dx <= 0) throw Error("Finite-volume grid faces must be strictly increasing.");
    const long double roundoff = 8.0L * std::numeric_limits<double>::epsilon() *
        std::max({std::abs(static_cast<long double>(faces.front())),
                  std::abs(static_cast<long double>(faces.back())), spacing});
    const long double tolerance = std::min(spacing / 200, roundoff);
    for (std::size_t i = 1; i < faces.size(); ++i) {
        const long double interval = static_cast<long double>(faces[i]) - faces[i - 1];
        if (interval <= 0 || std::abs(interval - spacing) > tolerance)
            throw Error("Finite-volume grid faces must be strictly increasing and uniformly spaced.");
    }
    return dx;
}

Result solve(std::span<const double> faces, std::span<const double> initial, std::size_t width,
             std::span<const double> times, const Settings& settings, const Flux& flux) {
    const auto started = Clock::now();
    if (settings.order != 1 && settings.order != 2)
        throw Error("Finite-volume order must be 1 or 2.");
    const double cflLimit = settings.order == 1 ? 1.0 : 0.5;
    if (!std::isfinite(settings.speed) || settings.speed < 0)
        throw Error("The characteristic speed bound must be finite and nonnegative.");
    if (!std::isfinite(settings.cfl) || settings.cfl <= 0 || settings.cfl > cflLimit)
        throw Error("CFL must be positive and at most 1 for first order or 0.5 for second order.");
    if (!settings.maxSteps || !settings.maxWork || !settings.maxValues ||
        !std::isfinite(settings.maxSeconds) || settings.maxSeconds <= 0 || !flux)
        throw Error("Finite-volume integration requires a flux callback and positive work, step, time and storage limits.");
    checkDeadline(settings, started);
    const double dx = uniformSpacing(faces);
    const auto cells = faces.size() - 1;
    if (!width || width > maximumWidth || initial.size() != cells * width || times.empty())
        throw Error("Finite-volume input requires one complete state per cell and at least one sample time.");
    if (times.size() > settings.maxValues / initial.size())
        throw Error("Retained finite-volume samples exceed the coordinate storage limit.");
    for (std::size_t i = 0; i < times.size(); ++i) {
        if (!std::isfinite(times[i]) || (i && times[i] <= times[i - 1]))
            throw Error("Finite-volume sample times must be finite and strictly increasing.");
    }
    if (std::ranges::any_of(initial, [](double value) { return !std::isfinite(value); }))
        throw Error("Finite-volume initial coefficients must be finite.");

    Result result;
    charge(3 * initial.size(), settings, result);
    result.values.reserve(times.size() * initial.size());
    result.values.insert(result.values.end(), initial.begin(), initial.end());
    result.initialIntegrals.resize(width);
    result.initialAbsoluteIntegrals.resize(width);
    result.maximumConservationDrift.resize(width);
    std::vector<long double> initialSums(width), initialAbsoluteSums(width), currentSums(width);
    collectIntegrals(initial, initialSums, initialAbsoluteSums);
    for (std::size_t k = 0; k < width; ++k) {
        result.initialIntegrals[k] = checkedValue(initialSums[k] * dx, "Initial signed integral overflowed.");
        result.initialAbsoluteIntegrals[k] =
            checkedValue(initialAbsoluteSums[k] * dx, "Initial integral of absolute magnitude overflowed.");
    }
    if (times.size() == 1) {
        checkDeadline(settings, started);
        return result;
    }

    std::vector<double> state(initial.begin(), initial.end()), next(initial.size());
    std::vector<double> stage(settings.order == 2 ? initial.size() : 0);
    Workspace workspace(faces, width, settings, flux, started, result);
    const long double maximumStep = settings.speed == 0 ? std::numeric_limits<long double>::infinity() :
        static_cast<long double>(settings.cfl) * dx / settings.speed;
    double time = times.front();
    for (const double target : times.subspan(1)) {
        while (time < target) {
            checkDeadline(settings, started);
            if (result.steps == settings.maxSteps)
                throw Error("Finite-volume integration exceeded its step limit.");
            const double end = nextTime(time, target, maximumStep);
            const long double step = static_cast<long double>(end) - time;
            const double reportedStep = checkedValue(step, "Finite-volume step is outside the real range.");
            if (settings.order == 1) {
                workspace.advance(state, next, time, step / dx);
            } else {
                workspace.advance(state, stage, time, step / dx);
                workspace.advance(stage, next, end, step / dx, state);
            }
            state.swap(next);
            time = end;
            if (result.steps == 0 || reportedStep < result.minStep) result.minStep = reportedStep;
            result.maxStep = std::max(result.maxStep, reportedStep);
            result.maxCfl = std::max(result.maxCfl, static_cast<double>(settings.speed * step / dx));
            ++result.steps;
            charge(state.size(), settings, result);
            collectIntegrals(state, currentSums);
            for (std::size_t k = 0; k < width; ++k) {
                const double drift = checkedValue(std::abs(currentSums[k] - initialSums[k]) * dx,
                                                  "Finite-volume conservation diagnostic overflowed.");
                result.maximumConservationDrift[k] = std::max(result.maximumConservationDrift[k], drift);
            }
        }
        charge(state.size(), settings, result);
        result.values.insert(result.values.end(), state.begin(), state.end());
    }
    checkDeadline(settings, started);
    return result;
}

Result solve2(std::span<const double> xFaces, std::span<const double> yFaces,
              std::span<const double> initial, std::size_t width,
              std::span<const double> times, const Settings& settings, const Flux2& flux,
              std::optional<std::array<double, 2>> directionalSpeeds) {
    const auto started = Clock::now();
    if (settings.order != 1 && settings.order != 2)
        throw Error("Finite-volume order must be 1 or 2.");
    const double cflLimit = settings.order == 1 ? 1.0 : 0.5;
    const auto speeds = directionalSpeeds.value_or(std::array{settings.speed, settings.speed});
    if (std::ranges::any_of(speeds, [](double speed) { return !std::isfinite(speed) || speed < 0; }))
        throw Error("Directional characteristic speed bounds must be finite and nonnegative.");
    if (!std::isfinite(settings.cfl) || settings.cfl <= 0 || settings.cfl > cflLimit)
        throw Error("CFL must be positive and at most 1 for first order or 0.5 for second order.");
    if (!settings.maxSteps || !settings.maxWork || !settings.maxValues ||
        !std::isfinite(settings.maxSeconds) || settings.maxSeconds <= 0 || !flux)
        throw Error("Finite-volume integration requires a flux callback and positive work, step, time and storage limits.");
    checkDeadline(settings, started);
    if (xFaces.size() < 3 || yFaces.size() < 3)
        throw Error("A periodic 2D finite-volume grid requires at least two cells and both boundary faces on each axis.");
    const double dx = uniformSpacing(xFaces);
    const double dy = uniformSpacing(yFaces);
    const auto nx = xFaces.size() - 1;
    const auto ny = yFaces.size() - 1;
    if (nx > maximumCells / ny) throw Error("A periodic 2D finite-volume grid supports at most 1,000,000 cells.");
    const auto cells = nx * ny;
    if (!width || width > maximumWidth || initial.size() != cells * width || times.empty())
        throw Error("Finite-volume input requires one complete state per cell and at least one sample time.");
    if (times.size() > settings.maxValues / initial.size())
        throw Error("Retained finite-volume samples exceed the coordinate storage limit.");
    for (std::size_t i = 0; i < times.size(); ++i) {
        if (!std::isfinite(times[i]) || (i && times[i] <= times[i - 1]))
            throw Error("Finite-volume sample times must be finite and strictly increasing.");
    }
    if (std::ranges::any_of(initial, [](double value) { return !std::isfinite(value); }))
        throw Error("Finite-volume initial coefficients must be finite.");

    const auto area = static_cast<long double>(dx) * dy;
    const auto rate = static_cast<long double>(speeds[0]) / dx + static_cast<long double>(speeds[1]) / dy;
    if (!std::isfinite(rate)) throw Error("The multidimensional CFL rate is outside the real range.");
    const auto maximumStep = rate == 0 ? std::numeric_limits<long double>::infinity() : settings.cfl / rate;
    Result result;
    charge(3 * initial.size(), settings, result);
    result.values.reserve(times.size() * initial.size());
    result.values.insert(result.values.end(), initial.begin(), initial.end());
    result.initialIntegrals.resize(width);
    result.initialAbsoluteIntegrals.resize(width);
    result.maximumConservationDrift.resize(width);
    std::vector<long double> initialSums(width), initialAbsoluteSums(width), currentSums(width);
    collectIntegrals(initial, initialSums, initialAbsoluteSums);
    for (std::size_t k = 0; k < width; ++k) {
        result.initialIntegrals[k] = checkedValue(initialSums[k] * area, "Initial signed integral overflowed.");
        result.initialAbsoluteIntegrals[k] =
            checkedValue(initialAbsoluteSums[k] * area, "Initial integral of absolute magnitude overflowed.");
    }
    if (times.size() == 1) {
        checkDeadline(settings, started);
        return result;
    }

    std::vector<double> state(initial.begin(), initial.end()), next(initial.size());
    std::vector<double> stage(settings.order == 2 ? initial.size() : 0);
    Workspace2 workspace(xFaces, yFaces, width, settings, flux, speeds, started, result);
    double time = times.front();
    for (const double target : times.subspan(1)) {
        while (time < target) {
            checkDeadline(settings, started);
            if (result.steps == settings.maxSteps)
                throw Error("Finite-volume integration exceeded its step limit.");
            const double end = nextTime(time, target, maximumStep);
            const auto step = static_cast<long double>(end) - time;
            const double reportedStep = checkedValue(step, "Finite-volume step is outside the real range.");
            if (settings.order == 1) {
                workspace.advance(state, next, time, step / dx, step / dy);
            } else {
                workspace.advance(state, stage, time, step / dx, step / dy);
                workspace.advance(stage, next, end, step / dx, step / dy, state);
            }
            state.swap(next);
            time = end;
            if (result.steps == 0 || reportedStep < result.minStep) result.minStep = reportedStep;
            result.maxStep = std::max(result.maxStep, reportedStep);
            result.maxCfl = std::max(result.maxCfl, static_cast<double>(step * rate));
            ++result.steps;
            charge(state.size(), settings, result);
            collectIntegrals(state, currentSums);
            for (std::size_t k = 0; k < width; ++k) {
                const double drift = checkedValue(std::abs(currentSums[k] - initialSums[k]) * area,
                                                  "Finite-volume conservation diagnostic overflowed.");
                result.maximumConservationDrift[k] = std::max(result.maximumConservationDrift[k], drift);
            }
        }
        charge(state.size(), settings, result);
        result.values.insert(result.values.end(), state.begin(), state.end());
    }
    checkDeadline(settings, started);
    return result;
}

} // namespace penta::pde_flux
