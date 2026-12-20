#include "penta/dynamics.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
constexpr double pi=std::numbers::pi;
void check(bool b,const char* hint) {
    if (!b) throw std::runtime_error(hint);
}
void near(double value,double expected,double tolerance=1.e-10) {
    if (!(std::abs(value-expected)<=tolerance*std::max(1.,std::abs(expected)))) {
        std::cerr<<"Expected "<<expected<<" but obtained "<<value<<'\n';
        throw std::runtime_error("Unexpected dynamic result.");
    }
}
template<class F> void rejects(F action) {
    try { action(); } catch (const std::invalid_argument&) {return;}
    throw std::runtime_error("Invalid dynamics input accepted.");
}
Component triangle() {
    Component c;
    c.mesh.dimension=2;
    c.mesh.vertices={{0,0},{1,0},{0,1}};
    c.mesh.cells={{{0,1,2}}};
    c.mesh.boundary={{{0,2},1},{{0,1},2},{{1,2},3}};
    c.selections={{"left",Entity::Boundary,{1},{}},{"bottom",Entity::Boundary,{2},{}},
                  {"tip",Entity::Vertex,{2},{}},{"edge",Entity::Boundary,{3},{}}};
    return c;
}
DynamicStudy oscillator() {
    // Only tip x is free. Shape N=x, area=1/2, consistent mass rho/12=1
    // and axial stiffness E/2=4. Hence angular frequency 2 rad/s.
    DynamicStudy m;
    m.solid.order=1;
    m.solid.mode="plane_stress";
    ElasticMaterial law;
    law.young=8;
    m.solid.regions={{"",law,12}};
    m.solid.boundaries={{"left","fixed"},{"bottom","roller",{},1}};
    return m;
}
void modesAndTime() {
    auto c=triangle();
    auto m=oscillator();
    const auto mode=modalDynamics(c,m,1).at(0);
    near(mode.frequency,1/pi);
    near(mode.residual,0);
    near(mode.displacement[1][0],1);
    m.displacement=mode.displacement;
    auto s=initialDynamics(c,m);
    near(s.acceleration[1][0],-4);
    near(s.solid.energy,2);
    for (int i=0;i<40;++i) {
        s=stepDynamics(c,m,s,.1);
        near(s.kinetic+s.solid.energy,2);
        near(s.solid.residual,0);
        near(s.solid.displacement[1][0],std::cos(2*(i+1)*std::atan(.1)));
    }
    near(s.time,4);
    m.spectralRadius=0;
    s=initialDynamics(c,m);
    for (int i=0;i<10;++i) s=stepDynamics(c,m,s,1);
    check(s.kinetic+s.solid.energy<.05,"Generalized alpha must dissipate underresolved oscillations.");
    m.massDamping=.6;
    m.stiffnessDamping=.1;
    m.spectralRadius=.7;
    auto error=[&](int count) {
        auto state=initialDynamics(c,m);
        for (int i=0;i<count;++i) state=stepDynamics(c,m,state,1./count);
        const double wd=std::sqrt(3.75);
        return std::abs(state.solid.displacement[1][0]-std::exp(-.5)*(std::cos(wd)+.5/std::sqrt(3.75)*std::sin(wd)));
    };
    check(error(32)<.28*error(16),"Expected second-order convergence for a damped mode.");
}
void drivenAndRelaxing() {
    const auto c=triangle();
    auto m=oscillator();
    const auto zero=initialDynamics(c,m);
    m.solid.nodalLoads={{},{1,0},{}};
    const auto loaded=stepDynamics(c,m,zero,.1);
    near(loaded.solid.displacement[1][0],.0025/1.01);
    near(zero.solid.displacement[1][0],0); // rollback-safe FSI iteration
    near(loaded.solid.applied[0],1);
    m.massDamping=.5;
    m.stiffnessDamping=.125;
    auto r=harmonicDynamics(c,m,.5/pi);
    near(r.real[1][0],.3);
    near(r.imaginary[1][0],-.1);
    near(r.residual,0);
    m.massDamping=m.stiffnessDamping=0;
    m.relaxationTime=1;
    m.relaxationFraction=.5;
    r=harmonicDynamics(c,m,.5/pi); // 4(1-0.5/(1+i))-1 = 2+i
    near(r.real[1][0],.4);
    near(r.imaginary[1][0],-.2);
    m.solid.nodalLoads.clear();
    m.solid.boundaries.push_back({"tip","prescribed",{.01},0});
    auto state=initialDynamics(c,m);
    for (double dt:{.015,.45,.535,2.}) {
        state=stepDynamics(c,m,state,dt);
        const double decay=std::exp(-state.time);
        near(state.solid.stress[0][0],.08*(.5+.5*decay));
        near(state.solid.energy,.0002*(.5+.5*decay*decay));
        near(state.solid.reactions[1][0],.04*(.5+.5*decay));
        near(state.kinetic,0);
    }
}
void quadraticAndFinite() {
    auto c=triangle();
    auto m=oscillator();
    m.solid.order=2;
    m.solid.mode="plane_strain";
    m.solid.regions.front().material.model="neo_hookean";
    m.solid.boundaries={{"left","fixed"},{"edge","traction",{.5}}};
    m.solid.boundaries.push_back({"bottom","roller",{},1});
    m.stiffnessDamping=.015;
    auto s=initialDynamics(c,m);
    near(s.solid.applied[0],.5*std::sqrt(2.));
    check(s.solid.displacement.size()==6,"P2 edge displacements missing.");
    s=stepDynamics(c,m,s,.2);
    check(s.kinetic>0 && s.solid.energy>0 && s.solid.iterations>=2 &&
          s.solid.volumeRatio[0]>0 && s.solid.residual<1e-8,"Finite-strain dynamic traction failed.");
    rejects([&]{modalDynamics(c,m,1);});
    m.relaxationTime=1;
    m.relaxationFraction=.2;
    rejects([&]{initialDynamics(c,m);});
}
void rigidMotion() {
    Component c;
    c.mesh.dimension=3;
    c.mesh.vertices={{0,0,0},{1,0,0},{0,1,0},{0,0,1}};
    c.mesh.cells={{{0,1,2,3}}};
    c.mesh.boundary={{{0,1,2}},{{0,1,3}},{{0,2,3}},{{1,2,3}}};
    auto m=oscillator();
    m.solid.mode="3d";
    m.solid.order=2;
    m.solid.boundaries.clear();
    m.solid.gravity={1,0,-2};
    rejects([&]{solveSolid(c,m.solid);}); // statics still rejects unrestrained bodies
    auto s=initialDynamics(c,m);
    near(s.solid.applied[0],2);
    for (int i=0;i<4;++i) s=stepDynamics(c,m,s,.25);
    for (auto u:s.solid.displacement) {
        near(u[0],.5);
        near(u[1],0);
        near(u[2],-1);
    }
    near(s.kinetic,5);
    near(s.solid.energy,0);
    near(s.solid.reaction[2],0);
}
Component square(Id n) {
    Component c;
    c.mesh.dimension=2;
    c.thickness={{.02},"m"}; // transverse membrane density and tension are already integrated
    for (Id j=0;j<=n;++j) for (Id i=0;i<=n;++i)
        c.mesh.vertices.push_back({double(i)/n,double(j)/n});
    for (Id j=0;j<n;++j) for (Id i=0;i<n;++i) {
        const Id a=j*(n+1)+i,b=a+1,d=a+n+1,e=d+1;
        c.mesh.cells.push_back({{a,b,e}});
        c.mesh.cells.push_back({{a,e,d}});
        if (!i) c.mesh.boundary.push_back({{a,d}});
        if (i+1==n) c.mesh.boundary.push_back({{b,e}});
        if (!j) c.mesh.boundary.push_back({{a,b}});
        if (j+1==n) c.mesh.boundary.push_back({{d,e}});
    }
    c.selections={{"rim",Entity::Boundary,{},{}},{"surface",Entity::Region,{},{}}};
    return c;
}
void heldExtension() {
    const auto c=square(4);
    auto m=oscillator();
    auto plane=c;
    plane.selections.push_back({"left",Entity::Boundary,{},std::array<double,6>{0,0,0,0,1,0}});
    plane.selections.push_back({"right",Entity::Boundary,{},std::array<double,6>{1,0,0,1,1,0}});
    plane.thickness={{1},"m"};
    m.solid.boundaries={{"left","fixed"},{"right","prescribed",{.01}}};
    m.solid.regions.front().material.young=1000;
    m.relaxationFraction=.6;
    m.relaxationTime=.25;
    const auto points=initialDynamics(plane,m).solid.space.points;
    for (const auto& p:points) m.displacement.push_back({.01*p[0]});
    auto state=initialDynamics(plane,m);
    for (int i=0;i<20;++i) {
        state=stepDynamics(plane,m,state,.05);
        near(state.solid.energy,.05*(.4+.6*std::exp(-8*state.time)));
        near(state.kinetic,0);
    }
}
void membraneWave() {
    const auto c=square(5);
    DynamicStudy m;
    m.tension=8;
    m.solid.order=2;
    m.solid.regions={{"surface",{},4}};
    m.solid.boundaries={{"rim","fixed"}};
    auto modes=modalDynamics(c,m,3);
    near(modes[0].frequency,1,.002);
    near(modes[1].frequency,std::sqrt(2.5),.005);
    near(modes[2].frequency,std::sqrt(2.5),.005);
    m.displacement=modes[0].displacement;
    const auto s=initialDynamics(c,m);
    near(s.solid.energy,.5*std::pow(2*pi*modes[0].frequency,2));
    const auto next=stepDynamics(c,m,s,.03);
    near(next.kinetic+next.solid.energy,s.solid.energy);
    m.displacement.clear();
    m.solid.bodyForce={.25};
    near(initialDynamics(c,m).solid.applied[0],.25);
}
void invalidInputs() {
    auto c=triangle();
    auto m=oscillator();
    auto s=initialDynamics(c,m);
    rejects([&]{stepDynamics(c,m,s,0);});
    rejects([&]{modalDynamics(c,m,2);});
    rejects([&]{harmonicDynamics(c,m,1);});
    m.solid.nodalLoads={{},{1,0},{}};
    rejects([&]{harmonicDynamics(c,m,1/pi);});
    m.solid.maxNewton=0;
    rejects([&]{initialDynamics(c,m);});
    m=oscillator(); m.spectralRadius=1.1;
    rejects([&]{initialDynamics(c,m);});
    m=oscillator(); m.solid.regions.front().density=0;
    rejects([&]{initialDynamics(c,m);});
    m=oscillator(); m.solid.limits.maxBytes=1000;
    rejects([&]{initialDynamics(c,m);});
    m=oscillator(); m.solid.order=2; m.solid.quadrature=2;
    rejects([&]{initialDynamics(c,m);});
    bool cancelled=false;
    try {stepDynamics(c,oscillator(),s,.01,[]{throw std::runtime_error("cancel");});}
    catch (const std::runtime_error& e) {cancelled=std::string(e.what())=="cancel";}
    check(cancelled,"Cancellation did not propagate.");
}
} // namespace
int main() {
    try {
        modesAndTime();
        drivenAndRelaxing();
        quadraticAndFinite();
        rigidMotion();
        heldExtension();
        membraneWave();
        invalidInputs();
        std::cout<<"Structural dynamics tests passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
