#include "penta/material_laws.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
void near(double actual,double expected,double eps=2.e-12) {
    if(!(std::abs(actual-expected)<=eps*std::max(1.,std::abs(expected)))) {
        std::cerr<<actual<<" != "<<expected<<"\n";
        throw std::runtime_error("Material result mismatch.");
    }
}
void rejects(auto f) {
    try { f(); } catch(const std::invalid_argument&) { return; }
    catch(const std::domain_error&) { return; }
    throw std::runtime_error("Invalid material accepted.");
}

void materialTests() {
    MaterialLibrary library;
    MaterialLaw formula;
    formula.name="strength";
    formula.unit="MPa";
    formula.formula="2*(1+x+y*z)*exp(-0.01*(T-300))";
    library.add(formula);
    double dT{};
    near(library.evaluate("strength","Pa",300,{.5,.5,1},&dT),4.e6);
    near(dT,-40000);
    auto other=library;
    near(other.evaluate("strength","kPa",310),2000*std::exp(-.1));
    rejects([&]{library.add(formula);});
    rejects([&]{library.evaluate("strength","V",300);});
    rejects([&]{library.evaluate("missing","Pa",300);});
    rejects([&]{library.evaluate("strength","Pa",300,{},nullptr,1);});
    formula.name="bad";
    formula.formula="1+missing";
    rejects([&]{library.add(formula);});

    MaterialLaw table;
    table.name="heat";
    table.unit="kW/(m*K)";
    table.temperatures={.25,.3,.4,.45};
    table.temperatureUnit="kK";
    table.samples={1,2,6,6};
    library.add(table);
    near(library.evaluate("heat","W/(m*K)",300,{},&dT),2000);
    near(dT,40);
    near(library.evaluate("heat",table.unit,275,{},&dT),1.5);
    near(dT,.02);
    rejects([&]{library.evaluate("heat",table.unit,200);});
    table.name="smooth";
    table.interpolation="pchip";
    table.extrapolation="constant";
    library.add(table);
    near(library.evaluate("smooth",table.unit,300,{},&dT),2);
    near(dT,450./(250/.02+200/.04));
    near(library.evaluate("smooth",table.unit,430,{},&dT),6);
    near(dT,0);
    near(library.evaluate("smooth",table.unit,200,{},&dT),1);
    near(dT,0);
    double last=0;
    for(int t=250;t<=450;++t) {
        const auto y=library.evaluate("smooth",table.unit,t,{},&dT);
        if(y<last-1.e-12 || y>6+1.e-12 || dT< -1.e-13) throw std::runtime_error("Lost monotonicity.");
        if(t!=250 && t!=300 && t!=400 && t!=450) {
            const double h=1.e-4;
            near(dT,(library.evaluate("smooth",table.unit,t+h)-library.evaluate("smooth",table.unit,t-h))/(2*h),1.e-9);
        }
        last=y;
    }
    table.name="bad";
    table.temperatures[1]=.25;
    rejects([&]{library.add(table);});
    table.temperatures[1]=.3;
    table.temperatureUnit="m";
    rejects([&]{library.add(table);});
    table.temperatureUnit="kK"; table.samples.pop_back();
    rejects([&]{library.add(table);});
    table.samples.push_back(std::numeric_limits<double>::quiet_NaN());
    rejects([&]{library.add(table);});

    MaterialLaw tensor;
    tensor.name="conductivity"; tensor.unit="S/m"; tensor.values={4,1,1,3};
    library.add(tensor);
    near(library.width(tensor.name),4);
    near(library.evaluate(tensor.name,"mS/m",300,{},&dT,2),1000);
    near(dT,0);
    tensor.name="anisotropic";
    tensor.values={2,0,0,0,3,0,0,0,4};
    library.add(tensor);
    near(library.evaluate(tensor.name,"S/m",300,{},nullptr,8),4);
    tensor.name="bad";
    tensor.values={1,1,1,1}; rejects([&]{library.add(tensor);});
    tensor.values={1,.2,0,1}; rejects([&]{library.add(tensor);});
    tensor.values.clear();
    tensor.temperatures={300,400}; tensor.samples={1,0,0,1,2,.5,.5,1};
    tensor.name="layer"; tensor.interpolation="pchip";
    library.add(tensor);
    near(library.evaluate("layer","S/m",350,{},&dT,1),.25);
    near(dT,.005);
}

void mechanicalTests() {
    MaterialLibrary library;
    MechanicalLaw m;
    m.elastic.young=1.e6;
    m.elastic.poisson=.35;
    m.density=1000;
    m.relaxationFraction=.3;
    m.relaxationTime=.25;
    library.addMechanical("polymer",m);
    DynamicStudy test;
    test.solid.mode="plane_strain";
    library.addRegion(test,"polymer","body");
    near(test.solid.regions.at(0).density,1000);
    near(test.relaxationTime,.25);
    near(test.relaxationFraction,.3);
    rejects([&]{library.addRegion(test,"polymer","left",.01);});
    m.elastic.model="neo_hookean";
    rejects([&]{library.addMechanical("rubber",m);});
    m.relaxationFraction=m.relaxationTime=0;
    library.addMechanical("rubber",m);
    rejects([&]{library.addRegion(test,"rubber","other");});
    SolidLaw solid(library.mechanical("rubber").elastic);
    if(!solid.finiteStrain()) throw std::runtime_error("Finite strain law missing.");
    near(solid.evaluate({}).J,1);
    near(solid.evaluate({}).energy,0,1.e-9);
}
} // namespace
int main() {
    try {
        materialTests(); mechanicalTests();
        std::cout<<"Material law checks passed.\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n'; return 1;
    }
}
