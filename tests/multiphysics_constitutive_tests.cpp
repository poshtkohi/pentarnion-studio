#include "penta/constitutive.hpp"
#include "penta/expression.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
int count=0;
std::string test;
void near(double value,double expected,double tol=1e-10) {
    ++count;
    if (!(std::abs(value-expected)<=tol*(1+std::abs(expected))))
        throw std::runtime_error(test+" expected "+std::to_string(expected)+", got "+std::to_string(value));
}
template<class Error> void rejects(const auto& f) {
    try { f(); }
    catch (const Error&) { ++count; return; }
    throw std::runtime_error(test+" should have been rejected");
}
void expressions() {
    test="second-order expression";
    for (const auto& source : {
        "x*y+2/x-1/y+x^y+(-x)^2+a^x", "hypot(x,y)+atan2(x,y)", "sin(x)+cos(x)+tan(x)",
        "asin(x)+acos(x/2)+atan(x)", "sinh(x)-cosh(x)+tanh(x)", "asinh(x)+acosh(y)+atanh(x)",
        "exp(x)+expm1(y)+log(x)+log2(x)+log10(y)+log1p(x)", "sqrt(y)+cbrt(x)+erf(x)+erfc(y)",
        "(x-y)^2*(x+y)+((x+y)/(x-y))^3", "a"}) {
        Expression e(source,{"x","y","a"});
        Point args{0.37,1.8,7},d{};
        std::array<double,2> g{};
        std::array<double,4> H{};
        const double value=e.secondOrder(args,g,H);
        near(value,e.evaluate(args,d));
        constexpr double h=1e-5;
        for (int i=0;i<2;++i) {
            near(g[i],d[i]);
            auto a=args,b=args;
            a[i]+=h; b[i]-=h;
            Point da{},db{};
            e.evaluate(a,da);
            e.evaluate(b,db);
            for (int j=0;j<2;++j) near(H[2*i+j],(da[j]-db[j])/(2*h),1e-7);
        }
    }
    std::array<double,1> v{},g{},H{};
    Expression("x^2",{"x"}).secondOrder(v,g,H);
    near(H[0],2);
    rejects<std::domain_error>([&]{ Expression("x^1.5",{"x"}).secondOrder(v,g,H); });
    near(H[0],2);
    rejects<std::invalid_argument>([&]{ Expression("x",{"x"}).secondOrder(v,g,{}); });
}
void tangent(const ElasticMaterial& mat,bool mixed=false,bool plane=false) {
    test=mat.model+(mixed?" mixed":"")+(plane?" plane stress":"");
    SolidLaw law(mat,mixed,plane);
    const double p=mixed ? 0.4 : 0,free=0.013;
    Tensor g={0.085,0.08,0.01,-0.02,-0.013,0.07,0.03,-0.04,0.06};
    if (plane) for (int i:{2,5,6,7,8}) g[i]=0;
    const auto response=law.evaluate(g,p,free);
    if (plane) near(response.stress[8],0);
    constexpr double h=1e-6;
    for (int j=0;j<9;++j) {
        if (plane && (j%3==2 || j>=6)) continue;
        auto a=g,b=g;
        a[j]+=h; b[j]-=h;
        const auto plus=law.evaluate(a,p,free),minus=law.evaluate(b,p,free);
        if (!mixed) near(response.piola[j],(plus.energy-minus.energy)/(2*h),1e-7);
        near(response.dPdp[j],(plus.volumeResidual-minus.volumeResidual)/(2*h),1e-7);
        for (int i=0;i<9;++i) {
            near(response.tangent[9*i+j],(plus.piola[i]-minus.piola[i])/(2*h),1e-7);
            near(response.tangent[9*i+j],response.tangent[9*j+i]);
        }
    }
    auto plus=law.evaluate(g,p,free+h),minus=law.evaluate(g,p,free-h);
    near(response.dRdfree,(plus.volumeResidual-minus.volumeResidual)/(2*h),1e-7);
    for (int i=0;i<9;++i) near(response.dPdfree[i],(plus.piola[i]-minus.piola[i])/(2*h),1e-7);
    if (mixed) {
        plus=law.evaluate(g,p+h,free);
        minus=law.evaluate(g,p-h,free);
        near(response.dRdp,(plus.volumeResidual-minus.volumeResidual)/(2*h),1e-7);
        for (int i=0;i<9;++i) near(response.dPdp[i],(plus.piola[i]-minus.piola[i])/(2*h),1e-7);
        const auto branch=law.evaluate(g,0,free);
        const auto stationary=law.evaluate(g,law.bulk()*branch.volumeResidual,free);
        const auto equivalent=SolidLaw(mat).evaluate(g,0,free);
        near(stationary.energy,equivalent.energy);
        near(stationary.volumeResidual,0);
        for (int i=0;i<9;++i) near(stationary.piola[i],equivalent.piola[i]);
    }
}
void laws() {
    ElasticMaterial m;
    m.young=25; m.poisson=0.25;
    auto s=SolidLaw(m,false,true).evaluate({0.1,0.2,0,0,-0.025});
    near(s.stress[0],2.5); near(s.stress[4],0); near(s.strain[8],-0.025); near(s.stress[1],2);
    const double free=freeExpansion(0.001,10,0.02,2);
    near(free,0.05);
    for (const auto& name : {"linear_elastic","neo_hookean","mooney_rivlin","yeoh","ogden",
                            "saint_venant_kirchhoff","custom","orthotropic","anisotropic"}) {
        m.model=name;
        m.energy.clear(); m.constants.clear();
        if (m.model=="mooney_rivlin") m.constants={4,1};
        if (m.model=="yeoh") m.constants={5,1,0.3};
        if (m.model=="ogden") m.constants={6,1.3,4,-2.4};
        if (m.model=="custom") m.energy="mu*(I1bar-3)/2+K*(J-1)^2/2+(I2bar-3)^2+0.1*(I1-I2)^2";
        if (m.model=="orthotropic") m.constants={20,25,32,0.2,0.15,0.1,6,7,9};
        if (m.model=="anisotropic") {
            m.constants.assign(36,0);
            for (int i=0;i<6;++i) m.constants[7*i]=25-i;
            m.constants[4]=m.constants[24]=1;
            m.constants[5]=m.constants[30]=2;
            m.constants[16]=m.constants[26]=3;
        }
        tangent(m);
        tangent(m,false,true);
        if (m.model!="orthotropic" && m.model!="anisotropic" && m.model!="custom" &&
            m.model!="saint_venant_kirchhoff") tangent(m,true);
        SolidLaw law(m);
        s=law.evaluate({free,0,0,0,free,0,0,0,free},0,free);
        for (double v:s.stress) near(v,0);
        near(s.energy,0);
        if (law.finiteStrain()) {
            s=law.evaluate({-1,-1,0,1,-1,0,0,0,0});
            near(s.energy,0); near(s.J,1);
            for (double v:s.stress) near(v,0);
            near(law.evaluate({}).tangent[10],10);
            rejects<std::domain_error>([&]{ law.evaluate({-2}); });
        }
    }
    m.constants[5]=3;
    rejects<std::invalid_argument>([&]{ SolidLaw law(m); });
    m.constants.clear(); m.model="neo_hookean"; m.poisson=0.5;
    rejects<std::invalid_argument>([&]{ SolidLaw law(m); });
    rejects<std::invalid_argument>([&]{ SolidLaw law(m,true,true); });
    s=SolidLaw(m,true).evaluate({},6);
    near(s.dRdp,0); near(s.volumeResidual,0);
    near(s.stress[0],-6); near(s.stress[4],-6); near(s.stress[8],-6);
}
void stresses() {
    test="stress invariants";
    const Tensor S{2,1,0,1,2,0,0,0,-5};
    const auto r=invariants(S);
    near(r.principal[0],3); near(r.principal[1],1); near(r.principal[2],-5);
    near(r.maxShear,4); near(r.hydrostatic,1./3);
    near(r.vonMises,std::sqrt(52.));
    const auto D=multiply3(multiply3(transpose3(r.directions),S),r.directions);
    for (int i=0;i<9;++i) near(D[i],i%4==0 ? r.principal[i/4] : 0);
    near(std::abs(determinant3(r.directions)),1);
    rejects<std::invalid_argument>([]{ invariants({1,2}); });
}
}
int main() try {
    expressions();
    laws();
    stresses();
    std::cout<<count<<" constitutive checks passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
