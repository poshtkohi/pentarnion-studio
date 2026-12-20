#include "penta/kinetics.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
int checks=0;
void check(bool ok) {
    ++checks;
    if (!ok) throw std::runtime_error("Local law check "+std::to_string(checks)+" failed");
}
void near(double x,double y) {
    check(std::abs(x-y)<1.e-12*(1+std::abs(y)));
}
template<class Error=std::invalid_argument>
void rejects(const auto& operation) {
    try { operation(); }
    catch (const Error& e) { check(*e.what()!='\0'); return; }
    throw std::runtime_error("Invalid local data accepted");
}

void laws() {
    const Point p{1.,2.,3.};
    const LocalLaw r("rate*g*(u-v)+x+2*y+3*z+4*t+offset",3,{"g","u","v","unused"},
                     {{"rate",2500,"mm/s"},{"offset",2,"ms"}});
    check(r.uses(0)&&r.uses(1)&&r.uses(2)&&!r.uses(3));
    rejects<std::out_of_range>([&]{(void)r.uses(4);});
    std::array<double,4> state{0.4,8,2,9},jac{};
    near(r.evaluate(p,0.5,state,jac),22.002);
    near(jac[0],15); near(jac[1],1); near(jac[2],-1); near(jac[3],0);
    near(r.evaluate(p,0.5,state),22.002);
    near(LocalLaw("x+y+t",2,{}).evaluate(p,0.5,{}),3.5);
    // Passive coordinates need no derivative at zero.
    const LocalLaw equation("a-g^2+sqrt(x)",2,{"g","a"});
    std::array<double,2> gate{0.5,0.25},row{};
    near(equation.evaluate({},0,gate,row),0);
    near(row[0],-1); near(row[1],1);
    rejects([&]{(void)equation.evaluate(p,0,state);});
    rejects([&]{(void)equation.evaluate(p,0,gate,jac);});
    rejects<std::domain_error>([&]{(void)equation.evaluate({-1,0,0},0,gate,row);});
    near(row[0],-1); near(row[1],1);
    rejects([]{LocalLaw("0",1,{});});
    rejects([]{LocalLaw("z",2,{});});
    rejects([]{LocalLaw("t",3,{"t"});});
    rejects([]{LocalLaw("u",2,{"u"},{{"u",1,"K"}});});
    rejects([]{LocalLaw("r",2,{},{{"r",1,"nonsense"}});});
    rejects([]{LocalLaw("r",2,{},{{"r",std::numeric_limits<double>::infinity(),"V"}});});
    rejects([]{LocalLaw("0",2,std::vector<std::string>(17));});
    rejects([]{LocalLaw("0",2,{},std::vector<Parameter>(97));});
    std::vector<std::string> states;
    std::vector<Parameter> parameters;
    for (int i=0;i<16;++i) states.push_back("u"+std::to_string(i));
    for (int i=0;i<96;++i) parameters.push_back({"p"+std::to_string(i),double(i),"1"});
    std::array<double,16> values{},gradient{};
    values[15]=2;
    near(LocalLaw("p95*u15",3,states,parameters).evaluate({},0,values,gradient),190);
    near(gradient[15],95);
}
void storage() {
    const auto start=timeWeights(0.125,false);
    near(start.a,8); near(start.b,0);
    const auto next=timeWeights(0.125,true);
    near(next.a,12); near(next.b,4);
    // BDF2 is exact on the quadratic t^2.
    for (int j=2;j<64;++j) {
        const double t=j*0.125,prev=t-0.125,older=prev-0.125;
        near(next.a*(t*t-prev*prev)-next.b*(prev*prev-older*older),2*t);
    }
    rejects([]{timeWeights(0,false);});
    rejects([]{timeWeights(-1,true);});
    rejects([]{timeWeights(std::numeric_limits<double>::denorm_min(),true);});
    rejects([]{timeWeights(std::numeric_limits<double>::quiet_NaN(),true);});
}
}
int main() {
    try {
        laws();
        storage();
        std::cout << checks << " local kinetics and time coefficient checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
