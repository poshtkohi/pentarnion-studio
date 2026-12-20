#include "constitutive_detail.hpp"
#include <cmath>
#include <stdexcept>

namespace penta::mp::mechanics {
namespace {
// Second-order forward jets of scalars with respect to the nine components
// of the elastic deformation gradient. Their Hessians are dP_e/dF_e.
struct Jet {
    double v=0;
    Tensor d{};
    std::array<double,81> h{};
};
Jet operator+(Jet a,const Jet& b) {
    a.v+=b.v;
    for (int i=0;i<9;++i) a.d[i]+=b.d[i];
    for (int k=0;k<81;++k) a.h[k]+=b.h[k];
    return a;
}
Jet operator*(double scale,Jet a) {
    a.v*=scale;
    for (double& d:a.d) d*=scale;
    for (double& h:a.h) h*=scale;
    return a;
}
Jet operator-(Jet a,double b) { a.v-=b; return a; }
Jet operator-(const Jet& a,const Jet& b) { return a+(-1)*b; }
Jet operator*(const Jet& a,const Jet& b) {
    Jet out{a.v*b.v};
    for (int i=0;i<9;++i) {
        out.d[i]=a.d[i]*b.v+b.d[i]*a.v;
        for (int j=0;j<9;++j) {
            int k=9*i+j;
            out.h[k]=a.h[k]*b.v+b.h[k]*a.v+a.d[i]*b.d[j]+b.d[i]*a.d[j];
        }
    }
    return out;
}
Jet power(const Jet& x,double exponent) {
    const double v=std::pow(x.v,exponent);
    const double d=v*exponent/x.v, h=d*(exponent-1)/x.v;
    Jet out=d*x;
    out.v=v;
    for (int i=0;i<9;++i) for (int j=0;j<9;++j) out.h[9*i+j]+=h*x.d[i]*x.d[j];
    return out;
}
using Matrix=std::array<Jet,9>;
Jet ogden(const Matrix& C,const Jet& scale,const std::vector<double>& constants) {
    // The scalar spectral function sum f(s_i) has curvature given by the
    // divided difference of f' in the eigenbasis. Its continuous limit
    // applies at repeated stretches, including the undeformed state.
    Matrix normal;
    Tensor value{},Q{};
    for (int k=0;k<9;++k) {
        normal[k]=scale*C[k];
        value[k]=normal[k].v;
    }
    Point s{};
    principalSystem(value,s,Q);
    if (!(s[2]>0)) throw std::domain_error("Ogden law requires strictly positive stretches.");
    Jet out{};
    for (int i=0;i<3;++i) for (int j=i;j<3;++j) {
        Jet change{};
        for (int m=0;m<3;++m) for (int n=0;n<3;++n)
            change=change+(Q[3*m+i]*Q[3*n+j])*normal[3*m+n];
        change.v=0;
        for (std::size_t k=0;k<constants.size();k+=2) {
            const double mu=constants[k],alpha=constants[k+1],r=0.5*alpha-1;
            const double slope=(mu/alpha)*std::pow(s[i],r);
            if (i==j) {
                out.v+=2*mu/(alpha*alpha)*std::expm1((0.5*alpha)*std::log(s[i]));
                out=out+slope*change;
            }
            const double delta=s[j]-s[i];
            const double divided=delta==0 ? slope*r/s[i]
                : slope*std::expm1(r*std::log1p(delta/s[i]))/delta;
            out=out+((i==j?0.5:1.)*divided)*(change*change);
        }
    }
    return out;
}
Jet customEnergy(const LawData& law,const std::array<Jet,5>& z) {
    const double mu=law.shear,K=law.bulk;
    const std::array<double,8> x{z[0].v,z[1].v,z[2].v,z[3].v,z[4].v,mu,K,K-2*mu/3};
    std::array<double,5> gradient{};
    std::array<double,25> hessian{};
    Jet out{law.energy->secondOrder(x,gradient,hessian)};
    for (int i=0;i<5;++i) {
        Jet increment=z[i];
        increment.v=0;
        out=out+gradient[i]*increment;
        for (int j=0;j<5;++j) {
            const double hij=hessian[5*i+j];
            if (hij!=0) for (int a=0;a<9;++a) for (int b=0;b<9;++b)
                out.h[9*a+b]+=hij*z[i].d[a]*z[j].d[b];
        }
    }
    return out;
}
Jet energy(const LawData& law,const Matrix& C,const Jet& J,double pressure) {
    const auto& m=law.material;
    const auto& c=m.constants;
    const double mu=law.shear,K=law.bulk;
    const Jet I1=C[0]+C[4]+C[8];
    if (m.model=="saint_venant_kirchhoff") {
        Jet E2{};
        for (int i=0;i<9;++i) {
            const Jet E=0.5*(C[i]-(i%4==0?1.:0.));
            E2=E2+E*E;
        }
        const Jet trace=0.5*(I1-3);
        return mu*E2+0.5*(K-2*mu/3)*(trace*trace);
    }
    const Jet scale=power(J,-2./3),I1bar=scale*I1,dev=I1bar-3;
    Jet W{};
    if (m.model=="neo_hookean") W=0.5*mu*dev;
    else if (m.model=="ogden") W=ogden(C,scale,c);
    else if (m.model=="yeoh") W=c[0]*dev+c[1]*(dev*dev)+c[2]*(dev*dev*dev);
    else {
        const Jet I2=C[0]*C[4]+C[4]*C[8]+C[8]*C[0]-C[1]*C[1]-C[5]*C[5]-C[2]*C[2];
        const Jet I2bar=scale*scale*I2;
        if (law.energy) return customEnergy(law,{I1,I2,J,I1bar,I2bar});
        W=c[0]*dev+c[1]*(I2bar-3);
    }
    const Jet theta=J-1;
    if (!law.mixed) return W+0.5*K*(theta*theta);
    // Derivatives use the mixed potential W_dev-p theta-p^2/(2K).
    // Report the stored energy at the current pressure separately.
    Jet mixed=W-pressure*theta;
    mixed.v=W.v+0.5*pressure*(pressure/K);
    return mixed;
}
} // namespace

MaterialPoint finiteResponse(const LawData& law,const Tensor& gradient,double pressure,double freeStrain) {
    Tensor F=gradient;
    F[0]+=1; F[4]+=1; F[8]+=1;
    MaterialPoint result;
    result.J=determinant3(F);
    const double stretch=1+freeStrain;
    if (!(stretch>0 && result.J>0 && std::isfinite(result.J)))
        throw std::domain_error("Finite strain requires det(F)>0 and a positive stress-free stretch.");
    Matrix A{},C{};
    for (int i=0;i<9;++i) {
        A[i].v=F[i]/stretch;
        A[i].d[i]=1;
    }
    for (int i=0;i<3;++i) for (int j=0;j<3;++j) {
        const int k=3*i+j;
        for (int n=0;n<3;++n) C[k]=C[k]+A[3*n+i]*A[3*n+j];
        result.strain[k]=0.5*(C[k].v*stretch*stretch-(i==j?1.:0.));
    }
    const Jet Je=A[0]*(A[4]*A[8]-A[5]*A[7])+A[1]*(A[5]*A[6]-A[3]*A[8])
                +A[2]*(A[3]*A[7]-A[4]*A[6]);
    if (!(Je.v>0 && std::isfinite(Je.v))) throw std::domain_error("Invalid elastic volume ratio.");
    const Jet W=energy(law,C,Je,pressure);
    result.energy=W.v;
    if (law.mixed) {
        result.volumeResidual=1-Je.v-pressure/law.bulk;
        result.dRdp=-1/law.bulk;
        result.dRdfree=3*Je.v/stretch;
    }
    for (int i=0;i<9;++i) {
        if (law.mixed) result.dPdp[i]=-Je.d[i]/stretch;
        result.piola[i]=W.d[i]/stretch;
        double chain=result.piola[i];
        for (int j=0;j<9;++j) {
            const int k=9*i+j;
            result.tangent[k]=W.h[k]/(stretch*stretch);
            chain+=result.tangent[k]*F[j];
        }
        result.dPdfree[i]=-chain/stretch;
    }
    const Tensor tau=multiply3(result.piola,transpose3(F));
    for (int i=0;i<9;++i) result.stress[i]=0.5*(tau[i]+tau[3*(i%3)+i/3])/result.J;
    return result;
}
} // namespace penta::mp::mechanics
