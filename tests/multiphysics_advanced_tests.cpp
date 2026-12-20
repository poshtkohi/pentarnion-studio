#include "penta/advanced.hpp"
#include "penta/physics.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void expect(bool valid,const char* reason) {
    ++checks;
    if (!valid) throw std::runtime_error(reason);
}
void near(double value,double reference,double tol=1e-7) {
    ++checks;
    if (!(std::abs(value-reference)<=tol))
        throw std::runtime_error("Expected "+std::to_string(reference)+", got "+std::to_string(value));
}
void rejects(auto fn,const std::string& why) {
    ++checks;
    try {fn();}
    catch (const std::exception& e) {
        if (std::string(e.what()).find(why)!=std::string::npos) return;
        throw std::runtime_error("Expected "+why+", got "+e.what());
    }
    throw std::runtime_error("Missing rejection of "+why);
}

Component strip() {
    Component c;
    c.name="strip";
    c.thickness={{.5},"m"};
    c.mesh={2,{{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}},
            {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
            {{{0,3},1},{{2,5},2},{{0,1},3},{{1,2},3},{{3,4},3},{{4,5},3}},
            {{{4,1},4}}};
    c.selections={{"all",Entity::Region,{1,2},{}},{"lead",Entity::Boundary,{1},{}},
                  {"ground",Entity::Boundary,{2},{}},{"joint",Entity::Interface,{4},{}}};
    c.materials={{"material","all",{}}};
    return c;
}
StudyPlan adaptive() {
    StudyPlan plan;
    auto& time=plan.adaptive.emplace();
    time.outputTimes={0,.1,.25,.5,.8,1};
    time.rtol=1e-8;
    time.atol={1e-10};
    time.maxStep=.1;
    return plan;
}
const SystemStudy thermal{"strip",{"T"},{},{}};
Component heater() {
    auto c=strip();
    c.parameters={{"power",4,"kW/m^3"}};
    addPhysics(c,{"heat_transfer","T",{{"conductivity","2"},{"capacity","1000"},
                                     {"source","power"},{"initial","300"}}});
    return c;
}
void switches() {
    // A 1 m^3 insulated body warms at 4 K/s, cools at 2 K/s and stops
    // cooling at the instant its mean temperature crosses 301 K.
    const auto c=heater();
    auto plan=adaptive();
    plan.events={{"reverse","power","",-2,.5},{"hold","power","T",0,0,0,301,-1}};
    plan.adaptive->end=1.5;
    plan.adaptive->outputTimes={.5,.75,1.25};
    const auto r=solveStudy({"Thermostat",{c}},thermal,plan);
    const auto& diag=r.diagnostics;
    expect(diag.eventIndices==std::vector<Id>{0,1},"Incorrect threshold direction or event order.");
    near(diag.eventTimes[0],.5,1e-13);
    near(diag.eventTimes[1],1,1e-6);
    near(r.parameters.at(0).value,0);
    near(c.parameters.at(0).value,4);
    const auto& frames=r.solution.frames;
    expect(frames.size()==5,"Outputs include unexpected internal steps.");
    for (const auto& f:frames) {
        const double T=f.time<=.5?300+4*f.time:std::max(301.,303-2*f.time);
        for (double y:f.values.at(0)) near(y,T,1e-6);
        near(f.stored[0],1000*T,.001);
    }
    near(r.solution.final.fields.front().balance,0,2e-6);
    expect(r.solution.steps==diag.steps.size() && r.solution.iterations>0,"Missing adaptive statistics.");
    // Resume after a switch. Do not replay a scheduled action at t=start.
    auto resumed=c;
    resumed.parameters[0].value=-2;
    plan.events[0].value=8;
    plan.adaptive->start=.5;
    plan.restarting=true;
    plan.initial=frames.at(1).values;
    const auto next=solveStudy({"Resume",{resumed}},thermal,plan);
    expect(next.diagnostics.eventIndices==std::vector<Id>{1},"Repeated scheduled event at restart.");
    near(next.diagnostics.eventTimes[0],1,1e-6);
    near(next.solution.final.fields[0].values[0],301,1e-6);
}
void stiffChemistry() {
    auto c=strip();
    addPhysics(c,{"chemical_reaction","A",{{"initial","1"},{"diffusivity","0.2"}}});
    addPhysics(c,{"chemical_reaction","B",{{"diffusivity","0.2"}}});
    c.reactions={{{"A","B"},{-1,1},"1000*A","mol/(m^3*s)"}};
    auto plan=adaptive();
    plan.adaptive->atol={1e-11,1e-10};
    plan.adaptive->outputTimes={.0005,.001,.005,.05,.2};
    plan.adaptive->initialStep=.0001;
    const auto r=solveStudy({"Stiff conversion",{c}},{"strip",{"B","A"},{},{}},plan);
    for (const auto& f:r.solution.frames) {
        const double a=std::exp(-1000*f.time);
        near(f.stored.at(1),a,2e-7);
        near(f.stored.at(0),1-a,2e-7);
        near(f.stored[0]+f.stored[1],1,1e-9);
    }
    const auto& diag=r.diagnostics;
    expect(diag.rejected>0,"Expected rejection of a large initial step.");
    const auto [lo,hi]=std::minmax_element(diag.steps.begin(),diag.steps.end());
    expect(*hi>1000*(*lo),"Integrator failed to adapt to two time scales.");
    // Even with no early sample to suggest an IC timescale, the fastest
    // conversion should honour the same tolerances over the full interval.
    plan.adaptive->outputTimes.clear();
    plan.adaptive->initialStep=0;
    c.reactions[0].rate="1e8*A";
    const auto fast=solveStudy({"Large rate ratio",{c}},{"strip",{"B","A"},{},{}},plan);
    near(fast.solution.frames.at(1).stored[1],0,1e-9);
    near(fast.solution.frames.at(1).stored[0],1,1e-9);
}
void electrothermal() {
    // Zero-capacity voltage initially has wrong interior values. The IDAS
    // IC solve must recover V=2-x before saving t=0. Heating at 2 W/m^3
    // gives a 1 K/s rise until the voltage doubles, then 4 K/s.
    auto c=strip();
    addPhysics(c,{"electric_currents","V",{{"conductivity","2"},{"initial","7"}}});
    addPhysics(c,{"heat_transfer","T",{{"capacity","2"},{"conductivity","1"},{"initial","300"}}});
    c.parameters={{"drive",2,"V"}};
    c.conditions={{"V","lead","fixed",{{},"V"},{},{},"drive",{}},
                  {"V","ground","fixed",{{0},"V"},{},{}}};
    c.couplings={{"joule_heating","V","T"}};
    auto plan=adaptive();
    plan.adaptive->atol={1e-11,1e-8};
    plan.events={{"double","drive","",4,.25}};
    const auto r=solveStudy({"Pulsed resistor",{c}},{"strip",{"V","T"},{},{}},plan);
    const auto& result=r.solution.final.fields;
    for (const auto& frame:r.solution.frames) {
        const double t=frame.time;
        const double T=t<.25?300+t:300.25+4*(t-.25);
        for (Id i=0;i<result[0].points.size();++i) {
            near(frame.values[0][i],(2-result[0].points[i][0])*(t<.25?1:2),1e-7);
            near(frame.values[1][i],T,1e-6);
        }
    }
    near(result[1].jouleBulk,8);
    near(result[1].integratedSource,8);
    near(result[1].balance,0,1e-5);
}
void initialStates() {
    auto c=heater();
    StudyPlan plan;
    plan.initial={std::vector<double>(6,290)};
    auto& fixed=plan.fixed.emplace();
    fixed.step=.1;
    const auto r=solveStudy({"Seed",{c}},thermal,plan);
    near(r.solution.frames.front().values.at(0).at(1),290);
    near(r.solution.final.fields.at(0).values.at(1),294);
    expect(r.diagnostics.steps.empty(),"Fixed study returned IDAS steps.");
    plan.initial.front().pop_back();
    rejects([&]{solveStudy({"Shape",{c}},thermal,plan);},"support");
    plan.initial.clear();
    plan.events={{"wrong","power","",0,.3}};
    rejects([&]{solveStudy({"Events",{c}},thermal,plan);},"adaptive");
    plan.adaptive.emplace();
    rejects([&]{solveStudy({"Methods",{c}},thermal,plan);},"one time");
    plan=adaptive();
    plan.adaptive->atol={1e-9,1e-7};
    rejects([&]{solveStudy({"Tolerances",{c}},thermal,plan);},"atol");
    plan=adaptive();
    plan.adaptive->outputTimes={.4,.3};
    rejects([&]{solveStudy({"Grid",{c}},thermal,plan);},"Output times");
    plan=adaptive();
    plan.events={{"missing","unknown","",1,.4}};
    rejects([&]{solveStudy({"Parameter",{c}},thermal,plan);},"unknown");
}
} // namespace
int main() {
    try {
        switches();
        stiffChemistry();
        electrothermal();
        initialStates();
        std::cout<<checks<<" advanced multiphysics checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<"Check "<<checks<<": "<<e.what()<<'\n';
        return 1;
    }
}
