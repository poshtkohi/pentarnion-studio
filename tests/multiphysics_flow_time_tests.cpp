#include "penta/flow_time.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void expect(bool ok,const char* msg) {
    ++checks;
    if (!ok) throw std::runtime_error(msg);
}
void near(double actual,double expected,double tol=1e-10) {
    ++checks;
    if (!(std::abs(actual-expected)<=tol)) {
        std::cerr<<"Expected "<<expected<<", got "<<actual<<", tolerance "<<tol<<"\n";
        throw std::runtime_error("Flow study mismatch.");
    }
}
void rejects(auto fn) {
    ++checks;
    try { fn(); } catch (const std::exception&) { return; }
    throw std::runtime_error("Expected flow study diagnostic.");
}

Component square(Id n) {
    Component c;
    c.name="cavity";
    auto& mesh=c.mesh;
    mesh.dimension=2;
    for (Id j=0;j<=n;++j) for (Id i=0;i<=n;++i)
        mesh.vertices.push_back({double(i)/n,double(j)/n});
    for (Id j=0;j<n;++j) for (Id i=0;i<n;++i) {
        const Id a=j*(n+1)+i,b=a+1,d=a+n+1,e=d+1;
        mesh.cells.push_back({{a,b,e}});
        mesh.cells.push_back({{a,e,d}});
        if (!i) mesh.boundary.push_back({{d,a},1});
        if (i+1==n) mesh.boundary.push_back({{b,e},2});
        if (!j) mesh.boundary.push_back({{a,b},3});
        if (j+1==n) mesh.boundary.push_back({{e,d},4});
    }
    c.selections={{"left",Entity::Boundary,{1},{}},{"right",Entity::Boundary,{2},{}},
                  {"walls",Entity::Boundary,{3,4},{}}};
    return c;
}

FlowPlan hotCold(const Component& c) {
    FlowPlan plan;
    plan.momentum.regions={{"",1,.01}};
    plan.momentum.tolerance=1e-8;
    plan.momentum.maxNewton=60;
    FlowScalar heat;
    heat.initial=300;
    heat.law.diffusion=.01;
    heat.law.boundaries={{"fixed",select(c.mesh,c.selections[0]),305},
                         {"fixed",select(c.mesh,c.selections[1]),295}};
    plan.scalars.push_back(heat);
    plan.buoyancy=Buoyancy{0,1,.001,300,{0,-10}};
    return plan;
}

void convection() {
    // Unit square and Rayleigh number 1000. Buoyancy induces clockwise
    // circulation. Advection warms the top and cools the bottom.
    const auto c=square(6);
    auto plan=hotCold(c);
    auto together=solveFlowStudy(c,plan);
    plan.momentum.solver="gmres";
    const auto iterative=solveFlowStudy(c,plan);
    plan.momentum.solver="auto";
    plan.buoyancy->monolithic=false;
    auto split=solveFlowStudy(c,plan);
    const auto& a=together.frames.at(0);
    const auto& b=split.frames.at(0);
    const auto& iterativeFrame=iterative.frames.at(0);
    expect(iterativeFrame.flow.linearIterations>0,"No coupled iterative solve.");
    near(iterativeFrame.scalars.at(0).inflow,a.scalars.at(0).inflow,2e-7);
    near(iterativeFrame.scalars.at(0).balance,0,2e-7);
    expect(a.coupledIterations>0 && b.coupledIterations>0,"Both strategies must iterate.");
    expect(a.coupledResidual<=plan.momentum.tolerance && b.coupledResidual<=plan.momentum.tolerance,
           "Buoyancy solve did not converge.");
    const auto& u=a.flow.velocity;
    const auto& temperature=a.scalars.at(0);
    expect(temperature.inflow>0.1,"The hot wall should supply more heat than conduction alone.");
    near(temperature.balance,0,2.e-7);
    near(b.scalars.at(0).balance,0,1.e-10);
    const auto& t=temperature.values;
    for (Id i=0;i<t.size();++i) {
        near(t[i],b.scalars[0].values.at(i),2.e-6);
        near(t[i],iterativeFrame.scalars.at(0).values.at(i),2.e-6);
        near(a.flow.pressure[i],b.flow.pressure.at(i),2.e-8);
        near(a.flow.pressure[i],iterativeFrame.flow.pressure.at(i),2.e-8);
    }
    for (Id i=0;i<u.size();++i) for (int j=0;j<2;++j) {
        near(u[i][j],b.flow.velocity.at(i)[j],2.e-8);
        near(u[i][j],iterativeFrame.flow.velocity.at(i)[j],2.e-8);
    }
    const auto& local=a.flow.space.domain.local;
    expect(u[local[22]][1]>0 && u[local[26]][1]<0,"Check vertical velocities near the hot and cold walls.");
    expect(t[local[38]]>300 && t[local[10]]<300,"Wrong sign of buoyancy or heat transport.");
    std::cout<<"Buoyancy iterations (monolithic, segregated) "<<a.coupledIterations<<" "
             <<b.coupledIterations<<", input "<<temperature.inflow<<" W\n";
    plan.buoyancy.reset();
    auto still=solveFlowStudy(c,plan);
    const auto& frame=still.frames.at(0);
    near(frame.scalars.at(0).inflow,.1);
    for (auto v:frame.flow.velocity) near(std::hypot(v[0],v[1]),0);
    for (Id i=0;i<t.size();++i)
        near(frame.scalars[0].values.at(i),305.-10*a.flow.space.points[i][0]);
    plan=hotCold(c);
    plan.momentum.method="picard";
    rejects([&]{solveFlowStudy(c,plan);});
    plan.momentum.method="newton";
    plan.buoyancy->temperature=1;
    rejects([&]{solveFlowStudy(c,plan);});
    plan.buoyancy->temperature=0;
    plan.buoyancy->relaxation=0;
    rejects([&]{solveFlowStudy(c,plan);});
}

void resolvedCavity() {
    // A 6,660-row coupled system selects GMRES automatically.
    // Rotate the cell list to exercise a different pressure datum.
    auto c=square(26);
    std::rotate(c.mesh.cells.begin(),c.mesh.cells.begin()+28,c.mesh.cells.end());
    const auto history=solveFlowStudy(c,hotCold(c));
    const auto& f=history.frames.at(0);
    expect(f.flow.linearIterations>f.flow.iterations,"Expected iterative mixed solve.");
    expect(f.coupledResidual<=1e-8,"Thermal cavity did not converge.");
    near(f.scalars.at(0).balance,0,2e-7);
    const double nu=f.scalars.at(0).inflow/.1;
    near(nu,1.118,0.002);
    std::cout<<"Cavity heat rate / conductive rate "<<nu
             <<", GMRES iterations "<<f.flow.linearIterations<<"\n";
}

FlowPlan plug() {
    // Uniform accelerating plug with periodic streamwise boundary and
    // impermeable slip walls. For rho=1 and f=exp(-t) e_x the exact
    // velocity is (1-exp(-t),0). No spatial approximation error.
    FlowPlan plan;
    plan.momentum.regions={{"",1,.05}};
    plan.momentum.boundaries={{"left","periodic",{},{},"right"},{"walls","slip"}};
    plan.momentum.extraForce=[](Id,const Bary&,const Point&,double t){return Point{std::exp(-t)};};
    plan.times={0.,1.};
    return plan;
}
void times() {
    const auto c=square(2);
    const double exact=1-std::exp(-1.);
    for (bool secondOrder:{false,true}) {
        auto plan=plug();
        plan.bdf2=secondOrder;
        auto error=[&](double dt) {
            plan.step=dt;
            const auto history=solveFlowStudy(c,plan);
            near(dt*history.steps.size(),1);
            const auto& flow=history.frames.at(1).flow;
            double u=flow.velocity.at(0)[0];
            for (auto row:flow.velocity) {
                near(row[0],u); near(row[1],0);
            }
            for (double p:flow.pressure) near(p,0);
            return std::abs(u-exact);
        };
        const double coarse=error(.125),fine=error(.0625);
        const double ratio=coarse/fine;
        std::cout<<(secondOrder?"BDF2":"BE")<<" plug errors "<<coarse<<" "<<fine<<", ratio "<<ratio<<"\n";
        expect(secondOrder?(ratio>3.7 && ratio<4.2):(ratio>1.9 && ratio<2.1),
               "Incorrect temporal order in the momentum equation.");
    }
    auto plan=plug();
    plan.adaptive=true;
    plan.rtol=.002;
    plan.atol=.0002;
    auto adaptive=solveFlowStudy(c,plan);
    expect(adaptive.rejected>0,"Step doubling must reject the initial one-second step.");
    expect(adaptive.errors.size()==adaptive.steps.size() && adaptive.steps.size()==adaptive.stepTimes.size(),
           "Adaptive diagnostics must retain every accepted step.");
    double t=0;
    for (Id i=0;i<adaptive.steps.size();++i) {
        t+=adaptive.steps[i];
        near(t,adaptive.stepTimes[i]);
        expect(adaptive.errors[i]>=0 && adaptive.errors[i]<=1,"Uncontrolled accepted step.");
    }
    near(t,1);
    const auto u=adaptive.frames.at(1).flow.velocity.at(0);
    near(u[0],exact,4.e-3);
    std::cout<<"Adaptive plug error "<<std::abs(u[0]-exact)<<", accepted "<<adaptive.steps.size()
             <<", rejected "<<adaptive.rejected<<"\n";
}

void eventAndRestart() {
    // The first endpoint after a switch must use BE. Carrying the old
    // BDF derivative through this event changes the piecewise linear ramp.
    const auto c=square(2);
    auto p=plug();
    p.momentum.extraForce=[](Id,const Bary&,const Point&,double t){return Point{t<=.37?1.:-.5};};
    p.times={0.,.6,1.};
    p.events={.37};
    p.step=.125;
    auto combined=solveFlowStudy(c,p);
    expect(std::count(combined.stepTimes.begin(),combined.stepTimes.end(),.37)==1,
           "Must land exactly on a scheduled switch even without an output request.");
    near(combined.frames[1].flow.velocity[0][0],.37-.5*(.6-.37));
    near(combined.frames[2].flow.velocity[0][0],.37-.5*(1.-.37));
    // A cold restart with scalar and velocity history at a scheduled stop
    // should reproduce a run that reset the derivative at that stop.
    p=plug();
    p.times={0.,.375,.5,1.};
    p.events={.375};
    p.step=.125;
    FlowScalar dye;
    dye.initial=1;
    dye.law.decay=.2;
    dye.law.diffusion=.04;
    dye.law.boundaries={{"inlet",select(c.mesh,c.selections[0])},{"outlet",select(c.mesh,c.selections[1])}};
    dye.profiles.push_back([](const Point&,double t){return 1+.5*t;});
    p.scalars.push_back(dye);
    combined=solveFlowStudy(c,p);
    auto& cut=combined.frames[1];
    p.initial={cut.flow.velocity,cut.flow.pressure,{cut.scalars[0].values}};
    p.times={.375,.5,1.};
    p.events.clear();
    const auto resumed=solveFlowStudy(c,p);
    for (Id k=0;k<resumed.frames.size();++k) {
        const auto& a=combined.frames.at(k+1);
        const auto& b=resumed.frames[k];
        near(a.time,b.time);
        for (Id i=0;i<a.flow.velocity.size();++i) {
            near(a.flow.velocity[i][0],b.flow.velocity.at(i)[0]);
            near(a.flow.velocity[i][1],b.flow.velocity.at(i)[1]);
        }
        for (Id i=0;i<a.flow.pressure.size();++i) {
            near(a.flow.pressure[i],b.flow.pressure.at(i));
            near(a.scalars[0].values.at(i),b.scalars[0].values.at(i));
        }
        near(a.scalars[0].balance,0);
        near(a.scalars[0].inventory,b.scalars[0].inventory);
        near(a.scalars[0].inflow,(1+.5*a.time)*a.flow.velocity[0][0]);
    }
}

void thermalHistory() {
    const auto c=square(4);
    auto p=hotCold(c);
    p.times={0,.05,.1};
    p.step=.025;
    // Add a passive concentration before the thermal component to ensure
    // the selected feedback and the passive histories never exchange roles.
    FlowScalar passive;
    passive.initial=1.7;
    p.scalars.insert(p.scalars.begin(),passive);
    p.buoyancy->temperature=1;
    auto whole=solveFlowStudy(c,p);
    p.buoyancy->monolithic=false;
    auto split=solveFlowStudy(c,p);
    for (Id i=1;i<whole.frames.size();++i) {
        const auto& a=whole.frames[i];
        const auto& b=split.frames.at(i);
        for (Id j=0;j<a.flow.velocity.size();++j)
            for (int k=0;k<2;++k) near(a.flow.velocity[j][k],b.flow.velocity.at(j)[k],2e-8);
        for (Id j=0;j<a.flow.pressure.size();++j) {
            near(a.scalars.at(0).values.at(j),passive.initial,1e-9);
            near(a.scalars.at(1).values.at(j),b.scalars.at(1).values.at(j),1e-6);
        }
        near(a.scalars[1].balance,0,1e-8);
    }
    // A changing scalar alone must be able to limit the adaptive step.
    auto curved=square(2);
    curved.mesh.midpoints[{0,1}]={.25,-.05};
    auto cooling=FlowPlan{};
    cooling.momentum.regions={{"",1,.1}};
    cooling.times={0.,1.};
    cooling.adaptive=true;
    cooling.rtol=1e-4;
    passive.initial=1;
    passive.law.decay=1;
    cooling.scalars={passive};
    const auto decay=solveFlowStudy(curved,cooling);
    expect(decay.rejected>0,"Controller ignored the scalar state.");
    const double measured=decay.frames.front().scalars[0].inventory;
    near(measured,1.+.05/3);
    const auto& last=decay.frames.back().scalars.at(0);
    near(last.inventory,measured*std::exp(-1.),.002);
    near(last.balance,0);
}
void thermalConstraints() {
    // At rest and uniform reference temperature the initial residual
    // vanishes identically. A closed steady cavity still lacks a datum.
    const auto c=square(3);
    auto p=hotCold(c);
    p.scalars[0].law.boundaries.clear();
    for (bool monolithic:{false,true}) {
        p.buoyancy->monolithic=monolithic;
        rejects([&]{solveFlowStudy(c,p);});
    }
    // Finite storage carries the prescribed initial amount.
    p.times={0.,.1};
    const auto transient=solveFlowStudy(c,p);
    near(transient.frames.back().scalars.at(0).inventory,300.);
    near(transient.frames.back().scalars.at(0).balance,0.);
    // A Robin wall at equilibrium supplies a steady datum.
    p.times.clear();
    p.scalars[0].law.boundaries={{"robin",select(c.mesh,c.selections[0]),300.,1.}};
    const auto steady=solveFlowStudy(c,p);
    near(steady.frames.front().scalars.at(0).inventory,300.);
}

void invalid() {
    const auto c=square(2);
    auto reject=[&](auto edit) {
        auto p=plug();
        edit(p);
        rejects([&]{solveFlowStudy(c,p);});
    };
    reject([](auto& p){p.times={0,1,1};});
    reject([](auto& p){p.times={0};});
    reject([](auto& p){p.times.clear();p.adaptive=true;});
    reject([](auto& p){p.events={0};});
    reject([](auto& p){p.events={1};});
    reject([](auto& p){p.events={.4,.1};});
    reject([](auto& p){p.step=.25;p.maxSteps=1;});
    reject([](auto& p){p.step=-1;});
    reject([](auto& p){p.rtol=0;});
    reject([](auto& p){p.atol=std::numeric_limits<double>::infinity();});
    reject([](auto& p){p.scalars.resize(17);});
    reject([](auto& p){p.initial.velocity.resize(1);});
    reject([](auto& p){p.initial.pressure.resize(1);});
    reject([](auto& p){p.initial.scalars={{1}};});
    reject([](auto& p){p.momentum.limits.maxDofs=10;});
    reject([](auto& p){p.momentum.limits.maxBytes=100;});
    rejects([&]{solveFlowStudy(c,plug(),[]{throw std::runtime_error("cancel");});});
}

} // namespace
int main() {
    try {
        convection(); resolvedCavity(); times(); eventAndRestart(); thermalHistory(); thermalConstraints(); invalid();
        std::cout<<checks<<" transient and coupled flow checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<"After "<<checks<<" checks: "<<e.what()<<'\n';
        return 1;
    }
}
