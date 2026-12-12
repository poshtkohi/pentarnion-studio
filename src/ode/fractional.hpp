#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::ode::fractional {

enum class Method { Pece, Implicit };
enum class ErrorKind { Input, Resource, Cancelled, Arithmetic };

struct Error : std::runtime_error {
    ErrorKind kind;
    Error(ErrorKind cause, const char* message) : std::runtime_error(message), kind(cause) {}
};

using Field = std::function<void(double, std::span<const double>, std::span<double>, std::span<double>)>;
// The adapter translates only explicitly classified recoverable field-domain
// failures. Other exceptions (including host work and cancellation) escape.
struct MathDomain : std::runtime_error { using std::runtime_error::runtime_error; };

struct Settings {
    double alpha = .5, lower = 0, step = 0, atol = 1e-10, rtol = 1e-8;
    Method method = Method::Pece;
    std::size_t maxNonlinear = 20, maxDamping = 16, maxWork = 40'000'000,
                maxHistoryCoordinates = 2'000'000;
    std::vector<double> metric;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct History {
    std::vector<double> initial, values, rhs;
    [[nodiscard]] std::size_t rows() const { return initial.empty() ? 0 : values.size()/initial.size(); }
};

struct Result {
    History history;
    std::string status;
    std::size_t rhsCalls = 0, jacobianCalls = 0, nonlinear = 0, rejectedTrials = 0,
                work = 0, historyWork = 0;
    double residual = 0, correction = 0;
};

struct Sample {
    std::vector<double> times, values, rhs;
    bool interpolated = false;
};

struct Discrepancy {
    std::vector<double> maximumByCoordinate;
    double maximumScaled = 0;
};

double parseOrder(std::string_view exact);
double uniformStep(double lower, double upper, std::size_t steps);
double node(double lower, double step, std::size_t index);
// k is the positive centered lag for the corrector weight; n is the
// accepted endpoint index in the initial-endpoint weight.
long double predictorWeight(long double alpha, std::size_t k);
long double interiorWeight(long double alpha, std::size_t k);
long double initialWeight(long double alpha, std::size_t n);

Result solve(const Settings&, const Field&, std::span<const double> initial,
             std::size_t finalIndex, History prior = {});
Sample sample(const Settings&, const History&, std::span<const double> requestedTimes,
              std::size_t outputStride, std::size_t firstIndex = 0);
Discrepancy compare(const Settings&, const History& coarse, const History& fine,
                    std::size_t stride);

} // namespace penta::ode::fractional
