#include <penta/verification.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace penta::mp;
namespace {
void expect(bool test) { if(!test) throw std::runtime_error("Verification check failed"); }
void reject(auto fn) {
    try { fn(); } catch(const std::exception&) { return; }
    throw std::runtime_error("Invalid verification data accepted");
}
}
int main() {
    using V=std::vector<double>;
    Mesh m{2,{{0,0},{1,0},{0,1}},{{{0,1,2},1}},{{{0,1},1},{{1,2},1},{{2,0},1}}, {}};
    auto dom=buildDomain(m,Entity::Region);
    auto exact=[](Point p,double t){return p[0]+2*p[1]+t;};
    const auto field=V{1,2,3};
    auto a=verifyField(dom,field,exact,1);
    expect(a.maximum<1e-14 && a.l2<1e-14 && a.json.find("PentaFieldError/1")!=std::string::npos);
    auto b=verifyField(dom,field,exact);
    expect(std::abs(b.l2-std::sqrt(.5))<1e-12 && b.maximum==1 && b.nodalError==V(3,1));
    // x^2 agrees at all nodes with x, yet the squared L2 error is 1/60.
    auto c=verifyField(dom,V{0,1,0},[](Point p,double){return p[0]*p[0];});
    expect(c.maximum==0 && std::abs(c.l2-std::sqrt(1./60))<1e-12);
    expect(std::abs(convergenceOrder(V{.3,.2,.05},V{.09,.04,.0025})-2)<1e-12);
    reject([&]{convergenceOrder(V{.1,.1},V{.2,.1});});
    reject([&]{convergenceOrder(V{.2,.1},V{0,.1});});
    reject([&]{verifyField(dom,V{1},exact);});
    reject([&]{verifyField(dom,field,exact,0,[]{throw std::runtime_error("cancel");});});
    ResidualFunction f=[](auto x,auto y,auto* jac){
        y[0]=x[0]*x[0]+x[1]; y[1]=x[0]*x[1];
        if(jac) *jac={{0,0,2*x[0]},{0,1,1},{1,0,x[1]},{1,1,x[0]}};
    };
    LinearAction good=[](auto d,auto y){y[0]=4*d[0]+d[1]; y[1]=3*d[0]+2*d[1];};
    LinearAction bad=[](auto,auto y){y[0]=0; y[1]=0;};
    expect(checkTangent(f,good,V{2,3})<1e-8);
    expect(checkTangent(f,bad,V{2,3})>.1);
    std::cout<<"P1 quadrature, verification and tangent checks passed\n";
}
