#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace penta::pde_flux {

class Error final : public std::runtime_error {
public:
    explicit Error(const char* message, bool wasCancelled = false)
        : std::runtime_error(message), cancelled(wasCancelled) {}
    const bool cancelled;
};

// Transform the state at the specified face into the physical normal flux.
// In 1D, the universal left-to-right face orientation passes normal = +1.
using Flux = std::function<void(double time, double facePosition, double normal,
                                std::span<const double> state, std::span<double> result)>;

// Deterministic physical flux on a rectangular 2D grid. Faces use the common
// positive orientation in their direction: (1,0) for x and (0,1) for y.
using Flux2 = std::function<void(double time, double faceX, double faceY,
                                 double normalX, double normalY,
                                 std::span<const double> state, std::span<double> result)>;

struct Settings {
    double speed = 0;
    double cfl = 0.4;
    int order = 2;
    std::size_t maxSteps = 1'000'000;
    std::uint64_t maxWork = 1'000'000'000;
    std::size_t maxValues = 8'000'000;
    double maxSeconds = 120;
    std::shared_ptr<std::atomic_bool> cancellation;
    std::function<void(std::uint64_t)> chargeWork;
};

struct Result {
    // Sample-major, then cell-major, then coefficient (the input field order).
    std::vector<double> values;
    std::vector<double> initialIntegrals, initialAbsoluteIntegrals, maximumConservationDrift;
    std::uint64_t steps = 0, fluxEvaluations = 0, work = 0;
    double minStep = 0, maxStep = 0, maxCfl = 0;
};

// The N+1 faces include both ends of the interval. There are N distinct
// interfaces because the ends are identified by the periodic boundary.
double uniformSpacing(std::span<const double> faces);

// initial contains the cell averages at times.front(). Output times must be
// strictly increasing. The last step in an output interval is shortened to
// end at the requested time.
Result solve(std::span<const double> faces, std::span<const double> initial, std::size_t width,
             std::span<const double> times, const Settings& settings, const Flux& flux);

// Both face axes contain both endpoints. There is one state per (y,x) cell
// and x varies fastest. Directional bounds default to Settings::speed on
// both axes. The reported CFL is dt*(speedX/dx + speedY/dy).
Result solve2(std::span<const double> xFaces, std::span<const double> yFaces,
              std::span<const double> initial, std::size_t width,
              std::span<const double> times, const Settings& settings, const Flux2& flux,
              std::optional<std::array<double, 2>> directionalSpeeds = {});

} // namespace penta::pde_flux
