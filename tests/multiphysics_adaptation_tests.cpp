#include "penta/adaptation.hpp"
#include "penta/physics.hpp"
#include "penta/spaces.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void expect(bool valid,const std::string& why) {
    ++checks;
    if (!valid) throw std::runtime_error(why);
}
void near(double value,double wanted,double tol=1e-8) {
    expect(std::abs(value-wanted)<=tol,"Expected "+std::to_string(wanted)+", obtained "+std::to_string(value));
}
void reject(auto test,const std::string& needle) {
    try {test();}
    catch (const std::exception& e) {
        expect(std::string(e.what()).find(needle)!=std::string::npos,e.what());
        return;
    }
    throw std::runtime_error("Missing rejection of "+needle);
}
Component strip() {
    Component c;
    c.name="strip";
    c.thickness={{.5},"m"};
    c.mesh={2,{{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}},
            {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
            {{{0,3},1},{{2,5},2},{{0,1},3},{{1,2},3},{{3,4},3},{{4,5},3}},
            {{{4,1},4}}};
    c.selections={{"all",Entity::Region,{1,2},{}},{"first",Entity::Region,{1},{}},
                  {"second",Entity::Region,{2},{}},{"lead",Entity::Boundary,{1},{}},
                  {"ground",Entity::Boundary,{2},{}},{"joint",Entity::Interface,{4},{}},
                  {"wall",Entity::Boundary,{3},{}},{"rim",Entity::Boundary,{},{}}};
    c.materials={{"material","all",{}}};
    return c;
}
const SystemStudy thermal{"strip",{"T"},{},{}};
void adjointAndFlux() {
    auto c=strip();
    addPhysics(c,{"heat_transfer","T",{{"conductivity","2"},{"source","16"}}});
    c.conditions={{"T","lead","fixed",{{330},"K"},{},{}},{"T","ground","fixed",{{290},"K"},{},{}}};
    const Model model{"Plate",{c}};
    Adaptation a;
    a.hp=true;
    a.control.quantity="mean";
    a.control.indicator="goal";
    a.control.minLevels=3;
    const auto r=solveAdaptiveMesh(model,thermal,{},a,true);
    const double mean=310+8./3;
    expect(r.history.size()==3 && r.hp.size()==3 && r.converged,"Three hp levels expected.");
    near(r.history[0].quantity+r.hp[0].goal,mean);
    expect(r.hp[0].raised>0 && r.hp[1].quadratic==4 && r.hp[1].split>0,"Missing p or h step.");
    near(r.history[1].quantity,mean);
    near(r.hp[1].goal,0);
    near(r.history[2].fieldChange,0);
    expect(r.goalIndicators.size()==r.component.mesh.cells.size(),"Incorrect localization.");
    for (double v:r.goalIndicators) expect(std::isfinite(v) && v>=0,"Invalid goal contribution.");
    const auto& u=r.solved.solution.final.fields.at(0);
    const auto d=domainSupport(r.component,Entity::Region,"");
    const auto side=[&](const char* name){return domainSupport(r.component,Entity::Boundary,name);};
    near(spaceFlux(d,side("ground"),u.faceFlux),28);
    near(spaceFlux(d,side("lead"),u.faceFlux),-12);
    near(spaceFlux(d,side("wall"),u.faceFlux),0);
    reject([&]{spaceFlux(d,domainSupport(r.component,Entity::Interface,"joint"),u.faceFlux);},"one side");
    const auto field=buildSpace(r.component,d,2);
    const auto values=probeSeries(field,u.values,1,{.25,.75});
    near(values.at(0),326.75);
    const auto display=sampleSpace(field,u.values);
    expect(!display.faces.empty() && display.points.size()==display.values.size(),"Broken tessellation.");
    for (Id i=0;i<display.points.size();++i) {
        auto x=display.points[i][0];
        near(display.values[i],330-20*x+4*x*(2-x));
    }
    a.control.quantity="integral";
    const auto integral=solveAdaptiveMesh(model,thermal,{},a,true);
    near(integral.history[0].quantity+integral.hp[0].goal,mean);
    a.control.maxWork=6;
    const auto limited=solveAdaptiveMesh(model,thermal,{},a,true);
    expect(!limited.converged && limited.status=="work_limit" && limited.history.size()==1,"Lost budget status.");
    a.control.quantity="maximum";
    reject([&]{solveAdaptiveMesh(model,thermal,{},a,true);},"stationary mean");
    a.control.indicator="combined";
    reject([&]{solveAdaptiveMesh(model,thermal,{},a);},"hp requires");
    reject([&]{solveAdaptiveMesh(model,thermal,{},a,true,[]{throw std::runtime_error("stop");});},"stop");
}
void timeAndSpace() {
    auto c=strip();
    c.parameters={{"pwr",4,"W/m^3"}};
    addPhysics(c,{"heat_transfer","T",{{"conductivity","1"},{"capacity","1"},{"source","pwr"},{"initial","300"}}});
    const Model model{"Pulse",{c}};
    StudyPlan plan;
    auto& t=plan.adaptive.emplace();
    t.outputTimes={0,.25,.5,.75,1};
    plan.events={{"off","pwr","",0,.5}};
    Adaptation a;
    a.times={.25,.5};
    a.space.orders={2};
    const auto r=solveAdaptiveMesh(model,thermal,plan,a);
    expect(r.changes.size()==2 && r.changes[0].before==4 && r.changes[0].oldDofs==15,"Missing mesh history.");
    expect(r.changes[0].newDofs==r.changes[1].oldDofs && r.changes[1].after>r.changes[0].after,"Bad transfer.");
    expect(r.solved.diagnostics.eventTimes.size()==1,"Duplicated or lost event.");
    near(r.solved.diagnostics.eventTimes[0],.5);
    const auto& frames=r.solved.solution.frames;
    expect(frames.size()==5,"Missing or duplicated samples.");
    for (Id j=0;j<frames.size();++j) {
        near(frames[j].time,t.outputTimes[j]);
        const auto& v=frames[j].values.at(0);
        expect(v.size()==r.changes.back().newDofs,"Outdated mesh.");
        for (double x:v) near(x,300+4*std::min(.5,frames[j].time),1e-6);
    }
    reject([&]{solveAdaptiveMesh(model,thermal,plan,a,true);},"separate");
    a.times={.5,.5};
    reject([&]{solveAdaptiveMesh(model,thermal,plan,a);},"increasing");
    a.times={1};
    reject([&]{solveAdaptiveMesh(model,thermal,plan,a);},"inside");
    a.times={.4};
    t.atol.assign(15,1e-9);
    reject([&]{solveAdaptiveMesh(model,thermal,plan,a);},"atol");
    plan={};
    plan.fixed=TimeOptions{0,1,.1,TimeMethod::BDF2};
    const auto fixed=solveAdaptiveMesh(model,thermal,plan,a);
    near(fixed.solved.solution.frames.back().stored.at(0),304,1e-6);
    auto nodal=model;
    auto& f=nodal.components.front().fields.front();
    f.initialExpression.clear();
    f.initial.assign(15,300.);
    const auto rerun=solveAdaptiveMesh(nodal,thermal,plan,a);
    near(rerun.solved.solution.frames.back().stored.at(0),304,1e-6);
    expect(rerun.component.fields.front().initial.size()==rerun.changes.front().newDofs,"Stale initial state.");
    a.control.maxWork=15;
    reject([&]{solveAdaptiveMesh(model,thermal,plan,a);},"work limit");
}
void mixedRestart() {
    auto c=strip();
    c.parameters={{"power",3,"1"}};
    Field u;
    u.name="u"; u.physics="equation"; u.unit="1"; u.sourceUnit="1/s";
    u.initial={1}; u.capacity={{1},"1"};
    auto v=u;
    v.name="v";
    c.fields={u,v};
    c.equations={{"u","",0,"0","power*x*x"},{"v","",0,"0","1"}};
    const SystemStudy st{"strip",{"u","v"},{},{}};
    StudyPlan plan;
    auto& t=plan.adaptive.emplace();
    t.outputTimes={.25,.5,.75}; t.rtol=1e-8; t.atol={1e-10,1e-9};
    // The exact mean reaches 3 at precisely the first mesh change.
    plan.events={{"stop","power","u",0,0,0,3,1}};
    Adaptation a;
    a.space.orders={2,1};
    a.times={.5,.625};
    const auto r=solveAdaptiveMesh({"Two tolerances",{c}},st,plan,a);
    expect(r.solved.diagnostics.eventTimes.size()==1,"Threshold fired more than once.");
    near(r.solved.diagnostics.eventTimes.at(0),.5,1e-7);
    for (const auto& frame:r.solved.solution.frames) {
        near(frame.stored.at(0),1+4*std::min(frame.time,.5),1e-6);
        near(frame.stored.at(1),1+frame.time,1e-6);
    }
    // Project the weak algebraic relation v = u^2 after the change of
    // space. Its mean on [0,2] is 1 + 8*t + (144/5)*t^2.
    c.fields[1].capacity={{0},"1"};
    c.equations.pop_back();
    c.kinetics={{"v","u*u-v",true}};
    a.space.orders={2,2};
    a.space.quadrature=8;
    plan.events.clear();
    for (bool fixed:{false,true}) {
        if (fixed) {
            plan.adaptive.reset();
            plan.fixed.emplace().step=.125;
        }
        const auto restart=solveAdaptiveMesh({"Constraint",{c}},st,plan,a);
        const auto& final=restart.component;
        const auto fe=buildSpace(final,domainSupport(final,Entity::Region,""),2);
        for (const auto& frame:restart.solved.solution.frames) {
            near(average(fe,frame.values[0]),1+4*frame.time,1e-6);
            near(average(fe,frame.values[1]),1+8*frame.time+28.8*frame.time*frame.time,1e-5);
        }
    }
}
void curvedRefinement() {
    auto c=strip();
    c.mesh.midpoints[EdgeKey{0,1}]={.5,-.1};
    c.mesh.midpoints[EdgeKey{3,4}]={.5,1.08};
    addPhysics(c,{"heat_transfer","T",{{"conductivity","1"}}});
    c.conditions={{"T","rim","fixed",{{},"K"},{},{},"2*x-3*y+1",{}}};
    Adaptation a;
    a.space.orders={2};
    a.control.quantity="mean";
    const auto r=solveAdaptiveMesh({"Curved",{c}},thermal,{},a,true);
    expect(r.converged && r.component.mesh.midpoints.size()>2,"Missing curved geometry.");
    near(r.history.front().quantity,r.history.back().quantity);
    const auto& u=r.solved.solution.final.fields.at(0);
    for (Id i=0;i<u.values.size();++i) near(u.values[i],2*u.points[i][0]-3*u.points[i][1]+1);
}
} // namespace
int main() try {
    adjointAndFlux();
    timeAndSpace();
    mixedRestart();
    curvedRefinement();
    std::cout << checks << " adaptation checks passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << checks << " checks, " << e.what() << '\n';
    return 1;
}
