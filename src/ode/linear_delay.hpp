#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <vector>

namespace penta::ode::delay {

enum class ErrorKind { Input, Resource, Cancelled, Arithmetic };

class Error final : public std::runtime_error {
public:
    Error(ErrorKind kind, const char* message) : std::runtime_error(message), kind(kind) {}
    ErrorKind kind;
};

struct GridRequest {
    std::span<const double> history;
    std::size_t dimension = 0, historyRows = 0, stepsPerDelay = 0, steps = 0;
    double delay = 0, t0 = 0;
    std::size_t maximumCoordinates = 2'000'000;
    std::uint64_t maximumWork = 100'000'000;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct LinearRequest : GridRequest {
    std::span<const double> current,delayed;
};

using DelayRhs=std::function<void(double,std::span<const double>,std::span<const double>,std::span<double>)>;

struct NonlinearRequest : GridRequest {
    DelayRhs rhs;
};

struct LinearResult {
    std::vector<double> times, values, derivatives, breakpoints, initialDerivativeJump;
    double step = 0, stepOperatorScale = 0;
    std::uint64_t work = 0;
    std::size_t evaluations = 0;
};

LinearResult solveLinear(const LinearRequest& request);
LinearResult solveNonlinear(const NonlinearRequest& request);

struct VariableRequest : NonlinearRequest {
    std::span<const double> schedule;
    double maximumStep=0;
    std::size_t maximumSteps=99'999;
};

struct VariableResult : LinearResult {
    double minimumDelay=0, maximumDelay=0;
};

using DelayLag=std::function<double(double,std::span<const double>)>;
// Physical time, present state and its physical-time derivative -> d(lag)/dt.
using DelayLagRate=std::function<double(double,std::span<const double>,std::span<const double>)>;

enum class DelayEventSearch { Bracketed, Stationary };
enum class DelayEventEvidence { Sampled, SignBracket, StationaryCandidate };

inline constexpr std::size_t maximumStateDependentLags=8;

struct BoundedStateLag {
    DelayLag callback;
    double minimum=0, maximum=0;
    DelayLagRate rate{};
};

struct StateDependentRequest : NonlinearRequest {
    DelayLag lag;
    double duration=0, maximumStep=0, minimumDelay=0, maximumDelay=0;
    std::size_t maximumSteps=99'999;
    // The optional list replaces lag/minimumDelay/maximumDelay together.
    // rhs receives one contiguous block of state coordinates per term.
    std::span<const BoundedStateLag> lagTerms;
    bool alignEvents=false;
    double eventTolerance=0; // Zero selects a scale-dependent time tolerance.
    std::size_t eventScanSubsteps=8;
    DelayEventSearch eventSearch=DelayEventSearch::Bracketed;
    double eventContactTolerance=0; // Zero selects a scale-dependent residual tolerance.
    DelayLagRate lagRate{}; // Used with the single-callback legacy layout.
};

struct StateDependentResult : LinearResult {
    std::vector<double> lags; // Sample-major, then lag order.
    std::vector<double> events; // Rows: physical event time, one-based lag, physical source time.
    std::size_t lagEvaluations=0;
    // Stationary search only. Rows match events and contain evidence code, residual and bracket width.
    std::vector<double> eventEvidence;
    std::size_t eventRateEvaluations=0;
    double sampledNeutralGain=0;
};

// Returns the induced infinity norm of the partial derivative with
// respect to all delayed derivative coordinates at the evaluated point.
using NeutralDelayRhs=std::function<double(double,std::span<const double>,std::span<const double>,
                                           std::span<const double>,std::span<double>)>;

struct NonlinearNeutralRequest : StateDependentRequest {
    NeutralDelayRhs neutralRhs;
    std::span<const double> historyDerivatives;
    double neutralGainLimit=.95;
    double compatibilityTolerance=1e-10;
};

struct NeutralRequest : LinearRequest {
    std::span<const double> neutral, historyDerivatives;
    double compatibilityTolerance=1e-10;
};

struct NeutralResult : LinearResult {
    double neutralNorm=0;
};

VariableResult solveVariable(const VariableRequest& request);
StateDependentResult solveStateDependent(const StateDependentRequest& request);
NeutralResult solveNeutral(const NeutralRequest& request);
StateDependentResult solveNonlinearNeutral(const NonlinearNeutralRequest& request);

} // namespace penta::ode::delay

