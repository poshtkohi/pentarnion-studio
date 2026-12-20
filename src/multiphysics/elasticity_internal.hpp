#pragma once
#include "mechanics_internal.hpp"

namespace penta::mp::solid_detail {
// Full Cartesian residual before support projection. Time integrators add
// inertia, damping and history at all nodes before computing support reactions.
// Space, study and cancellation callback must outlive the operator.
struct ElasticOperator {
    Support support;
    std::vector<Id> region;
    bool nonlinear=false;
    std::function<Vector(const Vector&,Matrix*,SolidSolution*)> evaluate;
};
ElasticOperator elasticOperator(const Component&,const SolidStudy&,const Space&,const Check&);
void validateSolid(const Component&,const SolidStudy&);
} // namespace penta::mp::solid_detail
