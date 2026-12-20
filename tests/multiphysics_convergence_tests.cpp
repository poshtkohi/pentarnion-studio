#include "penta/convergence.hpp"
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
// The strip is two metres long with a cross section of 0.5 m^2.
Component slab(double source) {
    auto c=strip();
    addPhysics(c,{"heat_transfer","T",{{"conductivity","2"},{"source",std::to_string(source)}}});
    c.conditions={{"T","lead","fixed",{{330},"K"},{},{}},
                  {"T","ground","fixed",{{290},"K"},{},{}}};
    return c;
}
SpatialResult run(const Component& c,const SpatialOptions& a={},const Limits& limits={}) {
    return solveConvergence({"Plate",{c}},{"strip",{"T"},{},limits},{},a);
}
void exactSolution() {
    auto c=slab(0);
    // The first segment alone is covered. Reapplying the box to the refined
    // mesh would mistakenly include a portion of the second segment.
    c.selections.push_back({"part",Entity::Boundary,{3},std::array<double,6>{0,0,0,1.6,0,0}});
    SpatialOptions a;
    a.minLevels=3;
    a.quantity="flux";
    a.boundary="ground";
    const auto r=run(c,a);
    expect(r.converged && r.status=="tolerance_reached","Affine flux should converge.");
    expect(r.history.size()==3 && r.history[2].cells==64 && r.history[2].dofs==45,"Wrong mesh growth.");
    for (const auto& h:r.history) {
        near(h.quantity,20);
        near(h.rms.at(0),0);
        expect(!h.rateValid,"No observed rate for constant data.");
    }
    expect(r.component.mesh.interfaces.size()==4,"Lost tagged interface.");
    expect(select(r.component.mesh,r.component.selections.back()).size()==4,"Selection drift.");
    expect(c.mesh.cells.size()==4 && c.selections.back().inherited.empty(),"Source mesh changed.");
    expect(r.indicators.size()==64 && r.jump.size()==64 && r.recovery.size()==64 &&
           r.residual.size()==64 && r.scores.size()==64,"Indicator size.");
    const auto& u=r.solved.solution.final.fields.at(0);
    for (Id i=0;i<u.values.size();++i) near(u.values[i],330-20*u.points[i][0]);
    for (const auto& [name,value]:std::vector<std::pair<std::string,double>>{
             {"mean",310},{"integral",310},{"minimum",290},{"maximum",330},{"source",0}}) {
        a.quantity=name;
        a.boundary.clear();
        a.minLevels=2;
        near(run(c,a).history.back().quantity,value);
    }
}
void convergence() {
    // Exact solution 330-20*x+4*x*(2-x). Its maximum stays at the fixed
    // boundary while the interior and the integral still change.
    const auto c=slab(16);
    SpatialOptions a;
    a.fieldRtol=0;
    a.levels=4;
    const auto insufficient=run(c,a);
    expect(!insufficient.converged && insufficient.status=="level_limit","False convergence at a fixed maximum.");
    near(insufficient.history.back().absolute,0);
    expect(insufficient.history.back().fieldChange>0,"Missing field discrepancy.");
    a.quantity="integral";
    const auto r=run(c,a);
    const double target=310+8./3;
    double before=1e9;
    for (const auto& h:r.history) {
        const auto err=std::abs(h.quantity-target);
        expect(err<before,"Integral should approach the exact quadratic result.");
        before=err;
    }
    expect(before<.05 && r.history[3].rateValid && r.history[3].rate>1.5,"Missing expected convergence order.");
    expect(!r.history[1].rateValid,"Rate requires three levels.");
    a.adaptive=true;
    a.indicator="residual";
    a.markFraction=.2;
    const auto local=run(c,a);
    expect(local.history.front().marked==1 && local.history.back().cells<r.history.back().cells,
           "Local marking did not reduce cell count.");
    expect(!local.history.back().rateValid,"Nonuniform levels lack a fixed refinement ratio.");
    double weight=0;
    for (double x:local.scores) weight+=x;
    near(weight,1);
    near(local.solved.solution.final.fields[0].integratedSource,16);
    a.quantity="maximum";
    a.fieldAtol=10;
    expect(run(c,a).history.size()==2,"Absolute tolerance should permit stopping.");
    // Exactly zero source scores trigger uniform refinement, not a no-op.
    expect(run(slab(0),a).history.back().cells==16,"Zero indicator fallback.");
}
void replay() {
    auto c=strip();
    c.parameters={{"power",4,"kW/m^3"}};
    addPhysics(c,{"heat_transfer","T",{{"conductivity","2"},{"capacity","1000"},
                                      {"source","power"},{"initial","300"}}});
    auto time=adaptive();
    time.events={{"off","power","",0,.5}};
    time.initial={{305,305,305,305,305,305}};
    SpatialOptions a;
    a.minLevels=3;
    a.adaptive=true;
    const auto replay=solveConvergence({"Pulse",{c}},{"strip",{"T"},{},{}},time,a);
    expect(replay.converged && replay.history.size()==3,"Transient field should converge.");
    for (const auto& level:replay.history) near(level.quantity,307,1e-5);
    const auto& diag=replay.solved.diagnostics;
    expect(diag.eventTimes.size()==1,"Events must replay on each mesh.");
    near(diag.eventTimes[0],.5);
    near(time.initial.front()[0],305);
    near(c.parameters[0].value,4);
}
void limitsAndErrors() {
    auto c=slab(16);
    SpatialOptions a;
    Limits limits;
    auto stops=[&](const std::string& status) {
        const auto r=run(c,a,limits);
        expect(!r.converged && r.status==status && r.history.size()==1 && r.component.mesh.cells.size()==4,
               "Expected the previous complete mesh and a limit status.");
    };
    limits.maxCells=15; stops("element_limit"); limits={};
    limits.maxDofs=10; stops("dof_limit"); limits={};
    limits.maxBytes=55000; stops("memory_limit"); limits={};
    a.maxWork=20; stops("work_limit");
    a.maxWork=5; rejects([&]{run(c,a);},"work_limit");
    a={}; a.levels=1; rejects([&]{run(c,a);},"min_levels");
    a={}; a.coordinate=1; rejects([&]{run(c,a);},"coordinate");
    a={}; a.indicatorFields={"T","T"}; rejects([&]{run(c,a);},"distinct");
    a={}; a.quantity="flux"; rejects([&]{run(c,a);},"boundary");
    a={}; a.markFraction=-1; rejects([&]{run(c,a);},"mark_fraction");
    rejects([&]{solveConvergence({"Slab",{c}},{"strip",{"T"},{},{}},{},{},
            []{throw std::runtime_error("cancelled");});},"cancelled");
}
} // namespace

int main() {
    try {
        exactSolution();
        convergence();
        replay();
        limitsAndErrors();
        std::cout << checks << " spatial study checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "After " << checks << " checks: " << e.what() << '\n';
        return 1;
    }
}
