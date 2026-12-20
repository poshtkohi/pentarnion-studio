#pragma once
#include "spaces.hpp"

namespace penta::mp {

// Boundary facet IDs refer to component.mesh.boundary. A subset may instead
// refer to component.mesh.interfaces bordering the flow region on one side.
// Unspecified faces are impermeable to the total scalar flux. Types:
//   fixed       nodal Dirichlet
//   inlet       prescribed incoming advective concentration or temperature
//   outlet      advective outflow (zero diffusive outflow)
//   robin       outward transfer coefficient * (field - value)
//   flux        prescribed inward total flux per area
//   insulated   zero total flux
struct TransportBoundary {
    std::string type;
    std::vector<std::size_t> facets;
    double value=0, coefficient=0;
    std::function<double(const Point&)> profile{}; // replaces value, point in m
    bool onInterface=false;
};

// One transported real coordinate, in SI. Flux = capacity * field *
// (velocity + drift - mobility * grad(potential)) - diffusion * grad(field).
// Heat uses volumetric heat capacity and conductivity. Species use capacity=1.
// Apply to each real coordinate of an algebra in its original basis order.
struct FlowTransport {
    double capacity=1, diffusion=1, source=0, decay=0;
    Point drift{};
    double mobility=0;
    std::vector<double> potential; // P1, in velocitySpace.domain.points order
    bool stabilize=true;
    std::vector<TransportBoundary> boundaries;
    Limits limits;
};

// Discrete derivative a0 * current + a1 * previous + a2 * older.
// All zeros for steady studies. History is in P1 node order.
struct TransportTime {
    double a0=0, a1=0, a2=0;
    std::span<const double> previous{}, older{};
};
struct TransportResult {
    std::vector<double> values, residual;
    double balance=0, source=0, storage=0, outflow=0, inflow=0, uptake=0;
    // Signed integrated outward rates in boundary declaration order.
    // Shared fixed-node reactions are partitioned by nodal face measure.
    std::vector<double> boundaryFlux;
    double inventory=0, decay=0;
};
// All scalar rows and columns are P1 nodes. Velocity columns are
// P2 node * spatialDimension + component. Accumulate repeated entries.
// Prescribed rows are field - datum. The other rows use the supplied state.
using EmitTransportEntry=std::function<void(std::size_t,std::size_t,double)>;
TransportResult linearizeTransport(const Component&,const Space& velocitySpace,
    std::span<const Point> velocity,const FlowTransport&,std::span<const double> values,
    const TransportTime&,const EmitTransportEntry& scalarJacobian,
    const EmitTransportEntry& velocityJacobian,const Check& check={});
TransportResult solveTransport(const Component&,const Space& velocitySpace,
    std::span<const Point> velocity,const FlowTransport&,const TransportTime& time={},
    const Check& check={});

} // namespace penta::mp
