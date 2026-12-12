#include "pde_flux/solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <numeric>
#include <string_view>
#include <vector>

namespace {

namespace flux = penta::pde_flux;
constexpr auto pi = std::numbers::pi_v<double>;
int checks = 0;

void require(bool condition, std::string_view description) {
    ++checks;
    if (!condition) throw std::runtime_error(std::string(description));
}

template<class Operation>
void reject(Operation operation, std::string_view description, bool cancelled = false) {
    try {
        operation();
    } catch (const flux::Error& error) {
        require(error.cancelled == cancelled, description);
        return;
    }
    require(false, description);
}

std::vector<double> faces(std::size_t cells, double first = 0, double length = 1) {
    std::vector<double> result(cells + 1);
    for (std::size_t i = 0; i <= cells; ++i)
        result[i] = first + length * static_cast<double>(i) / static_cast<double>(cells);
    return result;
}

flux::Flux2 scalarAdvection(double velocityX, double velocityY) {
    return [=](double, double, double, double nx, double ny, auto state, auto result) {
        result[0] = (nx * velocityX + ny * velocityY) * state[0];
    };
}

void uniformStateAndCfl() {
    constexpr std::size_t nx = 7;
    constexpr std::size_t ny = 5;
    constexpr std::size_t width = 3;
    const auto x = faces(nx, 2, 2);
    const auto y = faces(ny, -1.5, 3);
    const std::array times{0.0, 0.019, 0.173};
    const std::array state{0.125, -0.75, 2.0};
    std::vector<double> initial(nx * ny * width);
    for (std::size_t cell = 0; cell < nx * ny; ++cell)
        std::ranges::copy(state, initial.data() + cell * width);
    flux::Settings settings;
    settings.speed = 1;
    settings.cfl = 0.4;
    std::uint64_t charged = 0;
    settings.chargeWork = [&](std::uint64_t units) { charged += units; };
    std::array<std::size_t, 2> calls{};
    const auto observe = [&](double t, double px, double py, double normalX, double normalY,
                             std::span<const double> u, std::span<double> f) {
        if (t < times.front() || t > times.back()) throw std::runtime_error("Unexpected stage time.");
        if (normalX == 1 && normalY == 0) {
            if (std::find(x.begin(), x.end() - 1, px) == x.end() - 1 || !(py > y.front() && py < y.back()))
                throw std::runtime_error("Wrong x-face coordinates.");
            ++calls[0];
        } else if (normalX == 0 && normalY == 1) {
            if (std::find(y.begin(), y.end() - 1, py) == y.end() - 1 || !(px > x.front() && px < x.back()))
                throw std::runtime_error("Wrong y-face coordinates.");
            ++calls[1];
        } else throw std::runtime_error("Wrong 2D face orientation.");
        f[0] = -normalY * u[2];
        f[1] = normalX * u[2];
        f[2] = normalX * u[1] - normalY * u[0];
    };
    const auto result = flux::solve2(x, y, initial, width, times, settings, observe);
    require(result.values.size() == times.size() * initial.size(), "All requested samples are retained.");
    for (std::size_t i = 0; i < times.size(); ++i)
        require(std::ranges::equal(initial, std::span(result.values).subspan(i * initial.size(), initial.size())),
                "The uniform state is preserved exactly.");
    require(result.steps > 1 && result.minStep > 0 && result.minStep <= result.maxStep,
            "Bounds for actual accepted step lengths.");
    const double rate = 1 / flux::uniformSpacing(x) + 1 / flux::uniformSpacing(y);
    require(std::abs(result.maxCfl - result.maxStep * rate) < 1e-14 &&
            std::abs(result.maxCfl - settings.cfl) < 1e-13, "The reported CFL includes both directions.");
    require(charged == result.work, "The assembly charges are visible to the caller.");
    require(calls[0] == calls[1] && result.fluxEvaluations == calls[0] + calls[1] &&
            calls[0] == nx * ny * result.steps * 2, "Uniform interfaces reuse their identical physical flux.");
    for (std::size_t k = 0; k < width; ++k) {
        require(std::abs(result.initialIntegrals[k] - 6 * state[k]) < 1e-13,
                "Initial signed integrals use physical cell areas.");
        require(std::abs(result.initialAbsoluteIntegrals[k] - 6 * std::abs(state[k])) < 1e-13,
                "Initial absolute integrals use physical cell areas.");
        require(result.maximumConservationDrift[k] == 0, "Uniform conservation drifts are zero.");
    }
}

void unsplitOneStep() {
    const auto x = faces(3, 0, 2);
    const auto y = faces(2, -2, 3);
    const std::array<double, 6> initial{0.15, 1.2, -1.2, 2.6, 0.3, 1.5};
    constexpr double dt = 0.04;
    constexpr double vx = 0.7;
    constexpr double vy = -0.45;
    const std::array times{0.0, dt};
    flux::Settings settings;
    settings.order = 1;
    const auto result = flux::solve2(x, y, initial, 1, times, settings, scalarAdvection(vx, vy),
                                     std::array{vx, -vy});
    require(result.steps == 1, "The direct unsplit oracle uses one step.");
    const auto dx = flux::uniformSpacing(x);
    const auto dy = flux::uniformSpacing(y);
    for (std::size_t iy = 0; iy < 2; ++iy) {
        for (std::size_t ix = 0; ix < 3; ++ix) {
            const auto cell = iy * 3 + ix;
            const auto left = iy * 3 + (ix + 2) % 3;
            const auto above = (1 - iy) * 3 + ix;
            const double expected = initial[cell] + dt * vx / dx * (initial[left] - initial[cell])
                - dt * vy / dy * (initial[above] - initial[cell]);
            require(std::abs(result.values[initial.size() + cell] - expected) < 2e-15,
                    "The single Euler update combines two independent upwind flux divergences.");
        }
    }
}

void compareOneDirectionTo1D(bool firstAxis) {
    constexpr std::size_t nx = 34;
    constexpr std::size_t ny = 19;
    const auto x = faces(nx, -0.1, 2);
    const auto y = faces(ny, 0.2, 1.25);
    const auto& axis = firstAxis ? x : y;
    const auto length = axis.back() - axis.front();
    const auto velocity = firstAxis ? 0.7 : -1.2;
    const auto speed = std::abs(velocity);
    const std::array times{0.0, 0.071, 0.36};
    std::vector<double> line(axis.size() - 1);
    for (std::size_t i = 0; i < line.size(); ++i) {
        const double phase = 2 * pi * (std::midpoint(axis[i], axis[i + 1]) - axis.front()) / length;
        line[i] = 0.22 + std::sin(phase) + 0.17 * std::cos(2 * phase);
    }
    std::vector<double> plane(nx * ny);
    for (std::size_t iy = 0; iy < ny; ++iy)
        for (std::size_t ix = 0; ix < nx; ++ix) plane[iy * nx + ix] = line[firstAxis ? ix : iy];
    flux::Settings settings;
    settings.speed = speed;
    const auto one = flux::solve(axis, line, 1, times, settings,
        [=](double, double, double n, auto state, auto result) { result[0] = n * velocity * state[0]; });
    const auto two = flux::solve2(x, y, plane, 1, times, settings,
        scalarAdvection(firstAxis ? velocity : 0, firstAxis ? 0 : velocity),
        firstAxis ? std::array{speed, 0.0} : std::array{0.0, speed});
    require(one.steps == two.steps, "The inactive axis contributes zero to the CFL.");
    double worst = 0;
    for (std::size_t sample = 0; sample < times.size(); ++sample)
        for (std::size_t iy = 0; iy < ny; ++iy)
            for (std::size_t ix = 0; ix < nx; ++ix)
                worst = std::max(worst, std::abs(two.values[sample * plane.size() + iy * nx + ix] -
                                               one.values[sample * line.size() + (firstAxis ? ix : iy)]));
    require(worst < 3e-14, "Propagation along one axis agrees with the original 1D scheme on a rectangular grid.");
    require(two.maximumConservationDrift[0] < 1e-13, "The periodic one-axis run preserves the 2D integral.");
}

void timeDependentFlux() {
    const auto x = faces(5);
    const auto y = faces(3);
    const std::array times{0.25, 0.5};
    const std::vector<double> initial(15, 0);
    flux::Settings settings;
    const auto result = flux::solve2(x, y, initial, 1, times, settings,
        [=](double t, double px, double py, double normalX, double normalY, auto, auto output) {
            output[0] = t * (normalX * std::sin(2 * pi * px) + normalY * std::cos(2 * pi * py));
        });
    require(result.steps == 1 && result.maxCfl == 0, "A zero bound gives no CFL subdivision for a prescribed flux.");
    const auto dx = flux::uniformSpacing(x);
    const auto dy = flux::uniformSpacing(y);
    const auto integratedTime = (times.back() - times.front()) * (times.front() + times.back()) / 2;
    for (std::size_t iy = 0; iy < 3; ++iy) {
        for (std::size_t ix = 0; ix < 5; ++ix) {
            const auto dxFlux = (std::sin(2 * pi * x[(ix + 1) % 5]) - std::sin(2 * pi * x[ix])) / dx;
            const auto dyFlux = (std::cos(2 * pi * y[(iy + 1) % 3]) - std::cos(2 * pi * y[iy])) / dy;
            const auto expected = -integratedTime * (dxFlux + dyFlux);
            require(std::abs(result.values[initial.size() + iy * 5 + ix] - expected) < 2e-15,
                    "SSPRK2 uses both stage times and both directional fluxes.");
        }
    }
}

double standingWaveError(std::size_t nx, std::size_t ny) {
    constexpr std::size_t width = 9;
    constexpr std::size_t firstElectric = 1;
    constexpr std::size_t secondElectric = 2;
    constexpr std::size_t magnetic = 8;
    const auto x = faces(nx);
    const auto y = faces(ny);
    const auto dx = flux::uniformSpacing(x);
    const auto dy = flux::uniformSpacing(y);
    const auto sinc = [](double a) { return std::sin(a) / a; };
    const auto averageScale = sinc(pi * dx) * sinc(pi * dy);
    const auto omega = std::sqrt(2.0) * 2 * pi;
    const auto period = 2 * pi / omega;
    const std::array times{0.0, period / 8, period};
    std::vector<double> initial(nx * ny * width);
    for (std::size_t iy = 0; iy < ny; ++iy) {
        for (std::size_t ix = 0; ix < nx; ++ix) {
            const auto px = std::midpoint(x[ix], x[ix + 1]);
            const auto py = std::midpoint(y[iy], y[iy + 1]);
            initial[(iy * nx + ix) * width + magnetic] = averageScale * std::cos(2 * pi * px) * std::cos(2 * pi * py);
        }
    }
    flux::Settings settings;
    settings.speed = 1;
    const auto result = flux::solve2(x, y, initial, width, times, settings,
        [](double, double, double, double normalX, double normalY, auto u, auto f) {
            std::ranges::fill(f, 0);
            f[firstElectric] = -normalY * u[magnetic];
            f[secondElectric] = normalX * u[magnetic];
            f[magnetic] = normalX * u[secondElectric] - normalY * u[firstElectric];
        });
    double total = 0;
    double leakage = 0;
    for (std::size_t sample = 1; sample < times.size(); ++sample) {
        const auto electricScale = averageScale * std::sin(omega * times[sample]) / std::sqrt(2.0);
        const auto magneticScale = averageScale * std::cos(omega * times[sample]);
        for (std::size_t iy = 0; iy < ny; ++iy) {
            for (std::size_t ix = 0; ix < nx; ++ix) {
                const auto px = 2 * pi * std::midpoint(x[ix], x[ix + 1]);
                const auto py = 2 * pi * std::midpoint(y[iy], y[iy + 1]);
                const auto offset = sample * initial.size() + (iy * nx + ix) * width;
                total += std::abs(result.values[offset + firstElectric] + electricScale * std::cos(px) * std::sin(py));
                total += std::abs(result.values[offset + secondElectric] - electricScale * std::sin(px) * std::cos(py));
                total += std::abs(result.values[offset + magnetic] - magneticScale * std::cos(px) * std::cos(py));
                for (std::size_t k = 0; k < width; ++k)
                    if (k != firstElectric && k != secondElectric && k != magnetic)
                        leakage = std::max(leakage, std::abs(result.values[offset + k]));
            }
        }
    }
    require(leakage == 0, "All six inactive algebra coefficients remain zero.");
    require(*std::ranges::max_element(result.maximumConservationDrift) < 1e-13,
            "Periodic Maxwell integral drift stays at roundoff.");
    return total * dx * dy;
}

void rejectedInputs() {
    const auto f = faces(4);
    const auto g = faces(3);
    const std::array times{0.0, 0.2};
    const std::vector<double> initial(12, 1);
    const auto source = scalarAdvection(1, 0);
    flux::Settings settings;
    settings.speed = 1;
    auto invalid = g;
    invalid[1] += 0.01;
    reject([&] { (void)flux::solve2(f, invalid, initial, 1, times, settings, source); }, "Reject a nonuniform grid.");
    reject([&] { (void)flux::solve2(f, g, initial, 2, times, settings, source); }, "Reject a field of the wrong shape.");
    reject([&] { (void)flux::solve2(f, g, initial, 1, times, settings, source, std::array{1.0, -1.0}); },
           "Reject a negative directional speed.");
    settings.cfl = 0.6;
    reject([&] { (void)flux::solve2(f, g, initial, 1, times, settings, source); }, "Reject an excessive second-order CFL.");
    settings.cfl = 0.4;
    settings.maxValues = 23;
    reject([&] { (void)flux::solve2(f, g, initial, 1, times, settings, source); }, "Check retained storage before allocation.");
    settings.maxValues = 100;
    settings.maxWork = 36;
    reject([&] { (void)flux::solve2(f, g, initial, 1, times, settings, source); }, "Stop on the assembly work limit.");
    settings.maxWork = 100000;
    settings.maxSteps = 1;
    reject([&] { (void)flux::solve2(f, g, initial, 1, times, settings, source); }, "Stop on the step limit.");
    settings.maxSteps = 50;
    reject([&] { (void)flux::solve2(f, g, initial, 1, times, settings,
        [](double, double, double, double, double, auto, auto) {}); }, "Reject a flux with a missing coefficient.");
    settings.cancellation = std::make_shared<std::atomic_bool>(false);
    reject([&] { (void)flux::solve2(f, g, initial, 1, times, settings,
        [&](double, double, double, double, double, auto, auto output) {
            output[0] = 0;
            settings.cancellation->store(true);
        }); }, "Observe cancellation raised during a callback.", true);
}

} // namespace

int main() {
    try {
        uniformStateAndCfl();
        unsplitOneStep();
        compareOneDirectionTo1D(true);
        compareOneDirectionTo1D(false);
        timeDependentFlux();
        const auto coarse = standingWaveError(14, 11);
        const auto fine = standingWaveError(28, 22);
        require(fine < coarse / 1.5, "The linear Maxwell standing-wave error decreases under genuine 2D mesh refinement.");
        rejectedInputs();
        std::cout << checks << " conservative 2D finite-volume kernel checks passed.\n";
        std::cout << "Standing-wave summed absolute integral errors " << coarse << " and " << fine << '\n';
    } catch (const std::exception& error) {
        std::cerr << "2D finite-volume regression failure: " << error.what() << '\n';
        return 1;
    }
}
