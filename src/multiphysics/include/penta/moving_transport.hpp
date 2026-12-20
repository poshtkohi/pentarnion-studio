#pragma once
#include "moving_mesh.hpp"

namespace penta::mp {
// Conservative moving-domain transport. Spatial coefficients are in SI,
// and velocity is RELATIVE to the material mesh. A surface uses its
// tangential projection. Boundaries are closed to total relative flux
// except for explicit volume/surface exchange.
struct MovingLaw {
    double diffusion=0,decay=0,source=0;
    Point relativeVelocity{};
    std::function<Point(const Point&)> profile{}; // optional spatial velocity
};
using MovingValues=std::vector<std::vector<double>>; // real coordinate, P1 node
struct MotionTransport {
    std::string surface; // selected membrane, empty for whole boundary
    Entity location=Entity::Boundary; // or Interface
    MovingLaw bulk,membrane;
    double adsorption=0,desorption=0; // j = adsorption * bulk - desorption * membrane
    MovingValues bulkValues,surfaceValues; // one entry per coordinate or a uniform value in each row
    bool stabilize=true;
    Limits limits;
};
struct MovingTransportResult {
    MovingValues bulkValues,surfaceValues;
    std::vector<double> bulkBefore,bulkAfter,surfaceBefore,surfaceAfter;
    // Signed amounts over the step. exchange > 0 enters the surface.
    std::vector<double> exchange,production,balance;
};
// Backward Euler on moving P1 spaces. Mesh connectivity is fixed over one
// step. On a remesh boundary, transfer separately with remeshMoving first.
// Supply one field or both, in local domainSupport order. Algebra coordinate
// order is host-owned and no coordinate mixing is implied.
MovingTransportResult moveTransport(const Component& previous,const Component& current,
                                    const MotionTransport&,double dt,const Check& check={});
} // namespace penta::mp
