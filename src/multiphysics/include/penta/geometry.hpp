#pragma once
#include "basis.hpp"
#include "refinement.hpp"

namespace penta::mp {
using EdgeKey=std::array<std::size_t,2>;
struct Geometry {
    int dim=0,order=1;
    std::array<Point,10> nodes{};
    double thickness=1;
};
struct GeometryPoint {
    Point point{},normal{}; // normal follows node winding on surfaces
    std::array<Point,4> gradients{}; // physical gradients of barycentric coordinates
    double measure{}; // Jacobian times reference simplex measure and thickness
};
GeometryPoint mapGeometry(const Geometry&,const Bary&);
void validateGeometry(const Geometry&);
// Restrict a quadratic map to each reference child, preserving the curved domain.
void curveChildren(const Mesh&,Refinement&,const Check& check={});
} // namespace penta::mp
