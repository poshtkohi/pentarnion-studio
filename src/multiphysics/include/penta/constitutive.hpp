#pragma once
#include "mp.hpp"
#include <memory>

namespace penta::mp {
// SI, row-major tensors. Use young and poisson, or shear and bulk.
// nu=0.5 (or positive infinite bulk) requires the mixed formulation.
// constants holds one of the following lists, ordered along material axes.
// orthotropic: E1,E2,E3,nu12,nu23,nu13,G12,G23,G13
// anisotropic: 6x6 row-major, engineering strains xx,yy,zz,xy,yz,xz
// mooney_rivlin: C10,C01. yeoh: C10,C20,C30. ogden: mu1,alpha1,...
struct ElasticMaterial {
    std::string model="linear_elastic",energy{};
    double young=0,poisson=0,shear=0,bulk=0;
    std::vector<double> constants{};
};

struct MaterialPoint {
    Tensor stress{},strain{},piola{},dPdp{},dPdfree{};
    // tangent[9*a+b] = d piola[a] / d gradU[b] at fixed pressure
    std::array<double,81> tangent{};
    // Positive pressure means compression. dR/d gradU = dPdp.
    double energy=0,volumeResidual=0,dRdp=0,dRdfree=0,J=1;
};

// Immutable local law. Pass a zero third row and column for plane strain.
// For plane stress, the thickness strain is solved and condensed locally.
class SolidLaw {
    struct Data;
    std::shared_ptr<const Data> data_;
public:
    explicit SolidLaw(const ElasticMaterial&,bool mixed=false,bool planeStress=false);
    bool finiteStrain() const;
    double shear() const;
    double bulk() const;
    // freeStrain is an isotropic stress-free linear extension, e.g. alpha*dT.
    // Small strain reports sym(gradU), finite strain Green-Lagrange.
    // stress is Cauchy, piola is the first Piola stress in the reference body.
    MaterialPoint evaluate(const Tensor& gradU,double pressure=0,double freeStrain=0) const;
};

struct StressInvariants {
    double vonMises=0,maxShear=0,hydrostatic=0; // hydrostatic pressure is positive in compression
    Point principal{}; // descending order
    Tensor directions{}; // columns are unit principal directions
};
StressInvariants invariants(const Tensor& symmetric);
double determinant3(const Tensor& a);
Tensor transpose3(const Tensor& a);
Tensor multiply3(const Tensor& a,const Tensor& b);
double freeExpansion(double alpha,double deltaT,double beta=0,double deltaC=0);
} // namespace penta::mp
