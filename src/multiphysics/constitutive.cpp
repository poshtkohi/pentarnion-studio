#include "constitutive_detail.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace penta::mp {
using mechanics::LawData;
struct SolidLaw::Data : LawData {};

namespace {
template<class T> bool valid(const T& values) {
    return std::all_of(values.begin(),values.end(),[](double x){ return std::isfinite(x); });
}
void isotropic(LawData& law) {
    const auto& m=law.material;
    auto& c=law.material.constants;
    if (m.young!=0) {
        if (!(m.young>0 && m.poisson>-1 && m.poisson<=0.5) || m.shear!=0 || m.bulk!=0)
            throw std::invalid_argument("Use E>0 and -1<nu<=0.5, or shear and bulk moduli.");
        law.shear=m.young/(2*(1+m.poisson));
        law.bulk=m.poisson==0.5 ? std::numeric_limits<double>::infinity() : m.young/(3*(1-2*m.poisson));
    } else {
        if (m.poisson!=0) throw std::invalid_argument("Poisson ratio requires a Young modulus.");
        law.shear=m.shear;
        law.bulk=m.bulk;
    }
    double mu=law.shear;
    if (m.model=="mooney_rivlin") {
        if (c.empty()) c={mu/2,0};
        if (c.size()!=2) throw std::invalid_argument("Mooney-Rivlin requires C10,C01.");
        mu=2*(c[0]+c[1]);
    } else if (m.model=="yeoh") {
        if (c.empty()) c={mu/2,0,0};
        if (c.size()!=3) throw std::invalid_argument("Yeoh requires C10,C20,C30.");
        mu=2*c[0];
    } else if (m.model=="ogden") {
        if (c.empty()) c={mu,2};
        if (c.size()%2) throw std::invalid_argument("Ogden requires pairs of mu,alpha.");
        mu=0;
        for (std::size_t k=0;k<c.size();k+=2) {
            if (c[k+1]==0) throw std::invalid_argument("Ogden exponents cannot be zero.");
            mu+=c[k];
        }
    } else if (!c.empty()) throw std::invalid_argument("Unexpected material constants.");
    if (!(mu>0 && std::isfinite(mu) && law.bulk>0 && (law.mixed || std::isfinite(law.bulk))))
        throw std::invalid_argument("Positive shear and bulk required. Incompressibility requires mixed displacement-pressure.");
    if (law.shear!=0 && std::abs(mu-law.shear)>1e-9*mu)
        throw std::invalid_argument("Material coefficients disagree with specified small-strain shear modulus.");
    law.shear=mu;
}
MaterialPoint linear(const LawData& law,const Tensor& g,double pressure,double free) {
    constexpr int slot[9]={0,3,5,3,1,4,5,4,2};
    MaterialPoint r;
    r.J=1+g[0]+g[4]+g[8];
    Tensor elastic{};
    for (int i=0;i<9;++i) {
        r.strain[i]=0.5*(g[i]+g[3*(i%3)+i/3]);
        elastic[i]=r.strain[i]-(i%4==0 ? free : 0);
    }
    for (int i=0;i<9;++i) {
        for (int j=0;j<9;++j) {
            const double D=law.C[6*slot[i]+slot[j]];
            r.tangent[9*i+j]=D;
            r.piola[i]+=D*elastic[j];
            if (j%4==0) r.dPdfree[i]-=D;
        }
        r.energy+=0.5*r.piola[i]*elastic[i];
        if (law.mixed && i%4==0) {
            r.piola[i]-=pressure;
            r.dPdp[i]=-1;
        }
    }
    if (law.mixed) {
        r.volumeResidual=-(elastic[0]+elastic[4]+elastic[8])-pressure/law.bulk;
        r.dRdp=-1/law.bulk;
        r.dRdfree=3;
        r.energy+=0.5*pressure*(pressure/law.bulk);
    }
    r.stress=r.piola;
    return r;
}

// Enforce zero transverse traction by eliminating the out-of-plane gradient
// column. For a general linear anisotropic solid shear can couple to extension.
void condense(MaterialPoint& r,int k) {
    const double pivot=r.tangent[9*k+k];
    if (!(pivot>0)) throw std::domain_error("Nonpositive thickness stiffness.");
    for (int i=0;i<9;++i) if (i!=k) {
        const double factor=r.tangent[9*i+k]/pivot;
        for (int j=0;j<9;++j) r.tangent[9*i+j]-=factor*r.tangent[9*k+j];
        r.dPdfree[i]-=factor*r.dPdfree[k];
        r.piola[i]-=factor*r.piola[k];
    }
    for (int j=0;j<9;++j) r.tangent[9*k+j]=0;
    r.dPdfree[k]=r.piola[k]=0;
}
MaterialPoint linearPlane(const LawData& law,Tensor g,double free) {
    auto r=linear(law,g,0,free);
    // Save triangular rows to recover the eliminated strains.
    constexpr int k[3]={8,5,2};
    double rhs[3]{},U[3][3]{};
    for (int i=0;i<3;++i) {
        rhs[i]=-r.piola[k[i]];
        for (int j=i;j<3;++j) U[i][j]=r.tangent[9*k[i]+k[j]];
        condense(r,k[i]);
    }
    for (int i=2;i>=0;--i) {
        double u=rhs[i];
        for (int j=i+1;j<3;++j) u-=U[i][j]*g[k[j]];
        g[k[i]]=u/U[i][i];
    }
    const auto recovered=linear(law,g,0,free);
    r.J=recovered.J;
    r.strain=recovered.strain;
    r.energy=recovered.energy;
    r.stress=r.piola;
    return r;
}
MaterialPoint finitePlane(const LawData& law,Tensor g,double free) {
    g[8]=free;
    auto r=mechanics::finiteResponse(law,g,0,free);
    for (int iter=0;iter<40;++iter) {
        const double stiffness=r.tangent[80],residual=r.piola[8];
        if (!std::isfinite(residual) || !(stiffness>0))
            throw std::domain_error("Plane stress thickness iteration lost stability.");
        if (std::abs(residual)<=1e-11*law.shear+5e-15*stiffness*(1+g[8])) {
            condense(r,8);
            r.stress[8]=0;
            return r;
        }
        double change=-residual/stiffness;
        bool accepted=false;
        for (int j=0;j<25;++j,change*=0.5) {
            auto trial=g;
            trial[8]+=change;
            if (trial[8]<=-1) continue;
            try {
                auto candidate=mechanics::finiteResponse(law,trial,0,free);
                if (std::abs(candidate.piola[8])<std::abs(residual)) {
                    g=trial;
                    r=candidate;
                    accepted=true;
                    break;
                }
            } catch (const std::domain_error&) {
                // Retry inside the domain of a user-supplied energy.
            }
        }
        if (!accepted) break;
    }
    throw std::domain_error("Plane stress thickness solve did not converge.");
}
} // namespace

SolidLaw::SolidLaw(const ElasticMaterial& m,bool mixed,bool planeStress) {
    auto law=std::make_shared<Data>();
    law->material=m;
    law->mixed=mixed;
    law->planeStress=planeStress;
    const auto& model=m.model;
    const bool directional=model=="orthotropic" || model=="anisotropic";
    law->finite=!directional && model!="linear_elastic";
    if (!std::isfinite(m.young) || !std::isfinite(m.poisson) || !std::isfinite(m.shear) ||
        std::isnan(m.bulk) || !valid(m.constants)) throw std::invalid_argument("Invalid material constants.");
    if (mixed && (planeStress || directional || model=="custom" || model=="saint_venant_kirchhoff"))
        throw std::invalid_argument("Mixed pressure requires 3D or plane strain and a split isotropic energy.");
    if (model=="custom") {
        law->energy.emplace(m.energy,std::vector<std::string>{"I1","I2","J","I1bar","I2bar","mu","K","lambda"});
    } else if (!m.energy.empty()) throw std::invalid_argument("Specify an energy expression only for custom materials.");
    else if (law->finite && model!="saint_venant_kirchhoff" && model!="neo_hookean" &&
             model!="mooney_rivlin" && model!="yeoh" && model!="ogden")
        throw std::invalid_argument("Unknown solid material '"+model+"'.");
    if (!directional) isotropic(*law);
    if (!law->finite) {
        law->C=mechanics::stiffness(m,law->shear,law->bulk,mixed);
        if (directional) {
            const auto& C=law->C;
            law->shear=(C[21]+C[28]+C[35])/3;
            law->bulk=(C[0]+C[7]+C[14]+2*(C[1]+C[2]+C[8]))/9;
        }
    }
    data_=std::move(law);
}
bool SolidLaw::finiteStrain() const { return data_->finite; }
double SolidLaw::shear() const { return data_->shear; }
double SolidLaw::bulk() const { return data_->bulk; }
MaterialPoint SolidLaw::evaluate(const Tensor& g,double pressure,double free) const {
    const auto& law=*data_;
    if (!valid(g) || !std::isfinite(pressure) || !std::isfinite(free))
        throw std::domain_error("Nonfinite material state.");
    if (!law.mixed && pressure!=0) throw std::invalid_argument("Pressure requires a mixed solid law.");
    MaterialPoint r;
    if (law.planeStress) {
        if (g[2]!=0 || g[5]!=0 || g[6]!=0 || g[7]!=0 || g[8]!=0)
            throw std::invalid_argument("Plane stress requires an in-plane gradient.");
        r=law.finite ? finitePlane(law,g,free) : linearPlane(law,g,free);
    } else r=law.finite ? mechanics::finiteResponse(law,g,pressure,free) : linear(law,g,pressure,free);
    if (!valid(r.stress) || !valid(r.piola) || !valid(r.strain) || !valid(r.tangent) ||
        !valid(r.dPdp) || !valid(r.dPdfree) || !std::isfinite(r.energy) || !std::isfinite(r.J) ||
        !std::isfinite(r.volumeResidual) || !std::isfinite(r.dRdp) || !std::isfinite(r.dRdfree))
        throw std::domain_error("Nonfinite stress or tangent.");
    return r;
}
} // namespace penta::mp
