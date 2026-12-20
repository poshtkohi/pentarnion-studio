#pragma once
#include "flow.hpp"
#include "moving_mesh.hpp"

namespace penta::mp {
// Fixed-topology ALE on a prescribed motion. Use moving_wall on a fluid
// boundary to impose mesh velocity. Other flow conditions remain Eulerian.
struct AleFlowPlan {
    FlowStudy fluid;
    MotionStudy motion;
    std::vector<double> times; // strictly increasing, first entry is the initial state
    std::string method="be"; // be or bdf2 (one BE startup step)
    std::vector<Point> initialVelocity{};
    std::vector<double> initialPressure{};
};
struct AleFlowFrame {
    double time=0;
    MovedMesh mesh;
    FlowSolution flow;
};
struct AleFlowResult {
    std::vector<AleFlowFrame> frames;
};
AleFlowResult solveAleFlow(const Component&,const AleFlowPlan&,const Check& check={});
} // namespace penta::mp
