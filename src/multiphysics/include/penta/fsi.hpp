#pragma once
#include "ale_flow.hpp"
#include "dynamics.hpp"

namespace penta::mp {
// Two distinct components with geometrically coincident exterior interfaces.
// Motion and fluid wall conditions on the interface are added automatically.
// Empty times selects a stationary solve. Other studies start at times[0].
struct FsiPlan {
    FlowStudy fluid;
    SolidStudy solid;
    MotionStudy motion;
    std::string fluidBoundary,solidBoundary;
    std::vector<double> times;
    std::string method="aitken"; // aitken, newton or newton_krylov (condensed interface)
    double relaxation=.5, tolerance=1e-6, absoluteTolerance=1e-10; // last in metres
    std::size_t maxIterations=40;
    double massDamping=0, stiffnessDamping=0;
    std::vector<Point> initialVelocity{}; // fluid
    std::vector<double> initialPressure{};
};
struct FsiFrame {
    double time=0, kinetic=0; // solid kinetic energy in J
    MovedMesh mesh;
    FlowSolution flow;
    SolidSolution solid;
    std::vector<Point> solidVelocity,solidAcceleration;
    Point force{},transferred{}; // interface fluid force on structure and dual transfer, N
    double work=0, transferredWork=0; // same sign, final force times displacement increment, J
    double residual=0, velocityMismatch=0; // maximum absolute difference in m and m/s
    std::size_t iterations=0;
    std::vector<double> history,relaxations;
};
struct FsiResult {
    std::vector<FsiFrame> frames;
};
FsiResult solveFsi(const Component& fluid,const Component& solid,const FsiPlan&,const Check& check={});

struct TurekHron {
    Component fluid,solid;
    FsiPlan plan;
};
TurekHron turekHron(int variant=1,int level=0);
} // namespace penta::mp
