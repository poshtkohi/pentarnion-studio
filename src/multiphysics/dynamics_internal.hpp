#pragma once
#include "elasticity_internal.hpp"
#include "penta/dynamics.hpp"

namespace penta::mp::dynamics_detail {
using namespace solid_detail;
struct System {
    const DynamicStudy& study;
    const Check& check;
    int components;
    Space space;
    ElasticOperator elasticity;
    Matrix mass, stiffness, damping, lift;
    Vector force, prescribed;
    double storage=0;
    System(const Component&,const DynamicStudy&,const Check&);
    System(const System&)=delete;
    System& operator=(const System&)=delete;
    Vector field(const std::vector<Point>&) const;
    std::vector<Point> points(const Vector&) const;
    Matrix reduce(const Matrix&) const;
    Vector elastic(const Vector& u,const Vector& relaxed,Matrix* tangent) const;
    DynamicState snapshot(const Vector& u,const Vector& v,const Vector& a,const Vector& relaxed) const;
};
} // namespace penta::mp::dynamics_detail
