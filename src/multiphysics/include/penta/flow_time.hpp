#pragma once
#include "flow.hpp"
#include "flow_transport.hpp"

namespace penta::mp {
// A transported quantity uses one P1 scalar equation per real coordinate.
// An algebra's coordinate order is set by the client.
struct FlowScalar {
    FlowTransport law;
    double initial=0;
    // Optional prescribed boundary data at the physical time.
    std::vector<FlowScalarLaw> profiles{};
};
struct Buoyancy {
    std::size_t temperature=0;
    double density=1, beta=0, reference=0;
    Point gravity{};
    bool monolithic=true;
    double relaxation=.65;
};
struct FlowFrame {
    double time=0;
    FlowSolution flow;
    std::vector<TransportResult> scalars;
    std::size_t coupledIterations=0;
    double coupledResidual=0;
};
struct FlowInitial {
    std::vector<Point> velocity;
    std::vector<double> pressure;
    std::vector<std::vector<double>> scalars;
};
struct FlowPlan {
    FlowStudy momentum;
    std::vector<FlowScalar> scalars;
    std::optional<Buoyancy> buoyancy;
    std::vector<double> times; // empty = stationary, otherwise includes the initial time
    std::vector<double> events; // load discontinuities, restart at order one
    double step=0; // maximum step, 0 = requested intervals
    bool bdf2=true, adaptive=false;
    double rtol=1e-3, atol=1e-7;
    std::size_t maxSteps=10000;
    FlowInitial initial;
};
struct FlowHistory {
    std::vector<FlowFrame> frames; // requested snapshots, stationary has one
    std::vector<double> stepTimes, steps, errors;
    std::size_t rejected=0;
};
FlowFrame coupledFlowStep(const Component&,const FlowPlan&,const FlowStep&,
                          const FlowInitial& guess,const FlowInitial& older={},const Check& check={});
FlowHistory solveFlowStudy(const Component&,const FlowPlan&,const Check& check={});
} // namespace penta::mp
