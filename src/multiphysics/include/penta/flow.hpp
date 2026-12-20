#pragma once
#include "spaces.hpp"

namespace penta::mp {
// Incompressible Taylor-Hood P2/P1 on the whole component. All quantities
// except Component geometry are in SI. Callbacks receive position in metres,
// time in seconds. Empty selections on a region mean the whole volume.
using FlowVectorLaw=std::function<Point(const Point&,double)>;
using FlowScalarLaw=std::function<double(const Point&,double)>;
struct FlowRegion {
    std::string selection;
    double density=1, viscosity=1; // kg/m^3, Pa s (zero-shear viscosity for Carreau)
    FlowScalarLaw viscosityLaw{};
    std::string rheology="newtonian"; // power_law, carreau, bingham
    double index=1, timeConstant=1, infiniteViscosity=0, yieldStress=0, regularization=1e-6;
};
struct FlowBoundary {
    std::string selection, type; // no_slip, moving_wall, velocity, flow_rate, slip, pressure, normal_pressure, traction, periodic
    Point value{}; // value[0] for pressure or inward flow_rate (m^3/s), traction = stress * n
    FlowVectorLaw profile{}; // overrides value (pressure uses first component)
    std::string paired{}; // second selection for translation-periodic velocity and pressure
};
struct FlowStudy {
    std::vector<FlowRegion> regions;
    std::vector<FlowBoundary> boundaries;
    Point bodyForce{}; // N/m^3
    // Additional body force on original cell at a quadrature point.
    std::function<Point(std::size_t,const Bary&,const Point&,double)> extraForce{};
    bool stokes=false;
    std::string method="newton", solver="auto"; // picard, direct, gmres
    double tolerance=1e-8, gradDiv=0; // relative residual tolerance, grad-div viscosity (Pa s)
    std::size_t maxNewton=30, continuation=1;
    int quadrature=0;
    Limits limits;
};
struct FlowStep {
    double time=0;
    // Physical coefficients multiplying current, previous and older velocities,
    // including the inverse step size. Zero selects stationary momentum.
    std::array<double,3> bdf{};
    std::span<const Point> previous{}, older{};
    // Velocity of the mesh in P2 row order, m/s. An empty span means fixed coordinates.
    std::span<const Point> meshVelocity{};
    // Optional endpoint wall velocities for structural time integration.
    // Defaults to the coordinate derivative in meshVelocity.
    std::span<const Point> wallVelocity{};
    // Optional additive integral of -sigma*n times P2 trace shape function.
    // The two indices are the original boundary facet and the volume P2 node.
    std::function<void(std::size_t,std::size_t,const Point&)> wallLoad{};
};
struct FlowSolution {
    Space space;
    std::vector<Point> velocity;
    std::vector<double> pressure; // corner nodes, pressure datum zero mean if needed
    std::vector<Tensor> stress; // cell means of Cauchy stress
    std::vector<Point> vorticity; // cell means (z component in 2D)
    std::vector<double> viscosity, divergence; // cell means
    std::vector<double> flowRate; // integrated outward flux per original boundary facet
    std::vector<Point> force, wallShear; // force on wall (N), mean tangential traction on wall (Pa)
    double divergenceL2=0, divergenceMax=0, residual=0;
    std::size_t iterations=0,linearIterations=0,pressureGauges=0;
    std::vector<double> history;
};
// Postprocess an externally assembled solution with the same boundary
// projection and pressure datum as solveFlow. This does not iterate.
FlowSolution evaluateFlow(const Component&,const FlowStudy&,const FlowStep&,
    std::span<const Point> velocity,std::span<const double> pressure,const Check& check={});
FlowSolution solveFlow(const Component&,const FlowStudy&,const FlowStep& step={},
    std::span<const Point> initialVelocity={},std::span<const double> initialPressure={},const Check& check={});

// Derivatives of a full nodal component with respect to a reduced unknown.
// A slip wall can have several non-Cartesian directions at the same node.
struct FlowDirection { std::size_t node, column; Point axis; };
struct FlowLinearization {
    Space space;
    std::vector<Point> velocity;
    std::vector<double> pressure;
    std::vector<FlowDirection> directions;
    std::vector<std::size_t> pressureColumns;
    std::size_t velocityDofs=0; // first pressure column
    std::vector<double> pressureMass; // diagonal Schur approximation in reduced pressure order
    std::vector<double> state,residual;
    std::vector<std::size_t> gauges; // pressure pins, rows and columns eliminated by unit diagonal
};
using EmitFlowEntry=std::function<void(std::size_t row,std::size_t column,double value)>;
using EmitForceEntry=std::function<void(std::size_t row,std::size_t cell,const Bary& bary,
                                        const Point& position,const Point& derivative)>;
// Assemble projected residual and tangent at full convection strength.
// Entries are additive. Force callback emits weighted dR/d(extraForce).
FlowLinearization linearizeFlow(const Component&,const FlowStudy&,const FlowStep&,
    std::span<const Point> velocity,std::span<const double> pressure,
    const EmitFlowEntry& tangent,const EmitForceEntry& force={},const Check& check={});
} // namespace penta::mp
