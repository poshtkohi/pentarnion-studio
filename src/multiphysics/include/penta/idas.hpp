#pragma once
#include "events.hpp"

namespace penta::mp {
using EmitEntry=std::function<void(std::size_t,std::size_t,double)>;

// Real-valued F(t,y,y')=0. Emit sparse entries of dF/dy + cj*dF/dy'.
// Duplicate entries are summed. Rows and columns are zero based. Throw
// std::domain_error to reject a trial state, or any other exception to stop.
struct AdaptiveProblem {
    std::vector<double> initial,derivative; // omitted rates default to zero
    std::vector<int> differential; // 1 for dynamic DOFs, 0 for algebraic
    std::function<void(double,StateView,StateView,std::span<double>)> residual;
    std::function<void(double,StateView,StateView,double,const EmitEntry&)> jacobian;
    std::function<void(double,StateView,StateView)> frame; // post-event samples
    std::function<void()> check; // throw to cancel
    std::vector<TimeEvent> events;
};

AdaptiveReport solveAdaptive(const AdaptiveProblem&,const AdaptiveOptions&);
} // namespace penta::mp
