#pragma once
#include "spaces.hpp"

namespace penta::mp {
// Motion is total displacement from the reference geometry in metres.
// A profile receives a material point in metres and current time in seconds.
struct MotionBoundary {
    std::string selection; // boundary or interface, empty = entire exterior
    Point displacement{};
    std::function<Point(const Point&,double)> profile{};
    std::vector<Point> p2Displacement; // optional, full reference P2 order
};
struct MotionStudy {
    std::vector<MotionBoundary> boundaries;
    std::string method="laplace"; // laplace or elastic
    double poisson=.3; // dimensionless, for elastic smoothing
    double minJacobian=1.e-6; // hard lower bound on relative element Jacobian
    double remeshQuality=0; // set a positive threshold for a remesh request
    Limits limits;
};
struct MovedMesh {
    Component component; // original mesh units, material selections
    std::vector<Point> displacement,velocity; // mesh.vertices order, SI
    Space p2; // on the new geometry
    std::vector<Point> p2Velocity,p2Displacement; // P2 DOF order, SI
    // Relative to reference, and simplex mean ratio in [0,1].
    std::vector<double> jacobian,quality;
    double minJacobian=1,minQuality=1;
    double measure=0,previousMeasure=0,sweptVolume=0,gclError=0;
    bool needsRemesh=false;
};
// The exterior is held fixed except at explicitly prescribed nodes.
// Pass the previous geometry for incremental mesh velocity. The default
// previous geometry is the reference. No topology change is made here.
MovedMesh moveMesh(const Component& reference,const MotionStudy&,double time,
                   const Component* previous=nullptr,double previousTime=0,const Check& check={});

// P1 coordinates for fields. Empty selection means the entire entity.
Space movingSpace(const Component&,Entity,const std::string& selection={},const Check& check={});

// Refine affected cells and transfer scalar fields on the deformed domain.
// Coordinates are independent P1 fields in domainSupport() order.
struct RemeshField {
    Entity location=Entity::Region;
    std::string selection;
    std::vector<double> values;
};
struct MovingRemesh {
    Component component;
    Component reference; // populated only when a reference is supplied
    std::vector<RemeshField> fields;
    std::vector<double> before,after;
    bool remeshed=false;
};
MovingRemesh remeshMoving(const MovedMesh&,const MotionStudy&,std::span<const RemeshField> fields={},
                          const Check& check={},const Component* reference=nullptr);
} // namespace penta::mp