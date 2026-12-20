#pragma once
#include "penta/constitutive.hpp"
#include "penta/expression.hpp"

namespace penta::mp::mechanics {
using Stiffness = std::array<double,36>;
// Matrix for engineering strain in the material basis, including both
// symmetric shear components. Input shear components are not tensorial.
Stiffness stiffness(const ElasticMaterial& material,double shear,double bulk,bool mixed);
void principalSystem(const Tensor& a,Point& values,Tensor& directions);
struct LawData {
    ElasticMaterial material;
    Stiffness C{};
    std::optional<Expression> energy;
    double shear=0,bulk=0;
    bool finite=false,mixed=false,planeStress=false;
};
MaterialPoint finiteResponse(const LawData& law,const Tensor& gradient,double pressure,double freeStrain);
} // namespace penta::mp::mechanics
