#include "penta/high_order.hpp"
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
void exactQuadratic() {
    auto c=strip();
    addPhysics(c,{"heat_transfer","T",{{"conductivity","2"},{"source","16"}}});
    c.conditions={{"T","lead","fixed",{{330},"K"},{},{}},{"T","ground","fixed",{{290},"K"},{},{}}};
    const auto sim=solveHigher({"Plate",{c}},thermal,{},{{2}});
    const auto& y=sim.solution.final.fields.at(0);
    expect(y.values.size()==15 && y.points.size()==15 && y.reactions.size()==15,"Lost edge DOFs.");
    expect(y.cells.size()==4 && y.flux.size()==4 && y.cellSource.size()==4,"Invalid parent order.");
    for (Id i=0;i<y.values.size();++i) {
        const auto x=y.points[i][0];
        near(y.values[i],330-20*x+4*x*(2-x));
    }
    const auto space=buildSpace(c,domainSupport(c,Entity::Region,""),2);
    near(average(space,y.values),310+8./3);
    near(y.integratedSource,16);
    expect(y.faceFlux.size()==4,"Missing facet fluxes.");
    near(y.faceFlux[1][1],-12); // x=0, includes 0.5 m thickness
    near(y.faceFlux[2][0],28);  // x=2
    near(y.faceFlux[0][0]+y.faceFlux[3][1],0); // x=1, opposite traces
    near(std::accumulate(y.reactions.begin(),y.reactions.end(),0.),-16);
    near(y.balance,0);
    const auto linear=solveHigher({"Uniform",{c}},thermal,{},{{1}});
    expect(linear.solution.final.fields[0].values.size()==6,"Order 1 should retain the original vertices.");
    const auto mixed=solveHigher({"Varying",{c}},thermal,{},{{2},{{2,2,1,1}}});
    expect(mixed.solution.final.fields[0].values.size()==10,"Inconsistent interface constraint.");
    near(mixed.solution.final.fields[0].balance,0);
    auto tiny=thermal;
    tiny.limits.maxDofs=14;
    reject([&]{solveHigher({"Limit",{c}},tiny,{},{{2}});},"DOF");
    reject([&]{solveHigher({"Order",{c}},thermal,{},{{3}});},"order");
    reject([&]{solveHigher({"Rule",{c}},thermal,{},{{2},{},2});},"quadrature");
    reject([&]{solveHigher({"Local",{c}},thermal,{},{{2},{{2,1}}});},"order");
}

void curvedPatch() {
    auto c=strip();
    c.mesh.midpoints[EdgeKey{0,1}]={.5,-.1};
    c.mesh.midpoints[EdgeKey{3,4}]={.5,1.08};
    addPhysics(c,{"heat_transfer","T",{{"conductivity","1"}}});
    c.conditions={{"T","rim","fixed",{{},"K"},{},{},"2*x-3*y+1",{}}};
    // A physically linear harmonic solution composed with a quadratic
    // isoparametric map is exactly representable in the P2 space.
    const auto sim=solveHigher({"Curved",{c}},thermal,{},{{2}});
    const auto& y=sim.solution.final.fields[0];
    for (Id i=0;i<y.values.size();++i)
        near(y.values[i],2*y.points[i][0]-3*y.points[i][1]+1);
    near(y.measure,1.06);
    for (const auto& f:y.flux) { near(f[0],-2); near(f[1],3); }
    for (const auto& f:y.faceFlux) near(f[0]+f[1]+f[2],0);
}

void storage() {
    auto c=strip();
    // Linear in time but quadratic in space. Dynamic Dirichlet data
    // contribute to the off-diagonal capacity terms of the free DOFs.
    addPhysics(c,{"heat_transfer","T",{{"conductivity","1"},{"capacity","2"},
                    {"initial","1+x*x"},{"source","2*x*x-2*t"}}});
    c.conditions={{"T","lead","fixed",{{},"K"},{},{},"1+t",{}},
                  {"T","ground","fixed",{{},"K"},{},{},"5*(1+t)",{}}};
    for (bool adaptive:{false,true}) {
        StudyPlan plan;
        if (adaptive) {
            auto& a=plan.adaptive.emplace();
            a.outputTimes={.25,.5,.75};
            a.rtol=1e-9; a.atol={1e-10};
        } else {
            auto& t=plan.fixed.emplace();
            t.step=.25;
            t.method=TimeMethod::BDF2;
        }
        const auto r=solveHigher({"Dynamic",{c}},thermal,plan,{{2}});
        expect(r.solution.frames.size()==5,"Wrong number of output times.");
        const auto& points=r.solution.final.fields[0].points;
        for (const auto& fr:r.solution.frames) {
            near(fr.stored[0],(14./3)*(1+fr.time),1.e-6);
            for (Id i=0;i<points.size();++i) {
                const double x=points[i][0];
                near(fr.values[0][i],(1+x*x)*(1+fr.time),1.e-6);
            }
        }
    }
}

void mixedSpecies() {
    auto c=strip();
    addPhysics(c,{"transport_diluted_species","A",{{"initial","1+x*(2-x)"},{"diffusivity","0.1"}}});
    addPhysics(c,{"transport_diluted_species","B",{{"initial","0"},{"diffusivity","1"}}});
    c.reactions={{{"A","B"},{-1,1},"2*A","mol/(m^3*s)"}};
    StudyPlan time;
    time.fixed.emplace().step=.125;
    const auto r=solveHigher({"Reactive",{c}},{"strip",{"A","B"},{},{}},time,{{2,1}});
    expect(r.solution.frames.size()==9,"Mixed reaction time grid.");
    const auto& fields=r.solution.final.fields;
    expect(fields[0].values.size()==15 && fields[1].values.size()==6,"Incorrect mixed order.");
    for (Id i=0;i<r.solution.frames.size();++i) {
        const auto& f=r.solution.frames[i];
        near(f.stored[0],(5./3)*std::pow(.8,double(i)));
        near(f.stored[0]+f.stored[1],5./3);
    }
    near(fields[0].integratedSource+fields[1].integratedSource,0.);
}

void meanTrigger() {
    // The P2 integral mean of x^2 on [0,2] is 4/3. A vertex-only
    // mean or diagonal-mass approximation would switch too early.
    auto c=strip();
    c.parameters={{"power",3,"1"}};
    Field u;
    u.name="u";
    u.physics="equation";
    u.unit="1";
    u.sourceUnit="1/s";
    u.initial={1};
    u.capacity={{1},"1"};
    c.fields={u};
    c.equations={{"u","",0,"0","power*x*x"}};
    StudyPlan plan;
    auto& a=plan.adaptive.emplace();
    a.outputTimes={.25,.75};
    a.rtol=1e-8;
    a.atol={1e-10};
    plan.events={{"stop","power","u",0,0,0,3,1}};
    const auto sim=solveHigher({"Switch",{c}},{"strip",{"u"},{},{}},plan,{{2}});
    expect(sim.diagnostics.eventIndices==std::vector<Id>{0},"Missing quadratic mean switch.");
    near(sim.diagnostics.eventTimes.at(0),.5,1.e-7);
    near(sim.parameters.at(0).value,0);
    const auto& f=sim.solution.final.fields.at(0);
    for (Id i=0;i<f.values.size();++i) near(f.values[i],1+1.5*f.points[i][0]*f.points[i][0],1.e-6);
}

void constrainedRestart() {
    // Transfer the piecewise-linear coarse trace of v to a quadratic
    // space. The interpolation of u is exact, but v=u^2 needs projection.
    // A very thin plate also tests the local consistency check after
    // assembly when each integrated residual is much smaller than atol.
    for (bool small:{false,true}) {
        auto c=strip();
        if (small) {
            c.lengthUnit="mm";
            c.thickness={{1.e-6},"m"};
        }
        Field u;
        u.name="u";
        u.physics="equation";
        u.unit="1";
        u.sourceUnit="1/s";
        u.capacity={{1},"1"};
        auto v=u;
        v.name="v";
        v.capacity={{0},"1"};
        c.fields={u,v};
        c.equations={{"u","",0,"0","0"}};
        c.kinetics={{"v","u*u-v",true}};
        const auto space=buildSpace(c,domainSupport(c,Entity::Region,""),2);
        StudyPlan plan;
        auto& time=plan.fixed.emplace();
        time.start=.5;
        time.step=.25;
        plan.initial.resize(2);
        for (const auto& p:space.points) {
            const double x=p[0]*(small?1000.:1.);
            plan.initial[0].push_back(1+x);
            plan.initial[1].push_back(x<=1?1+3*x:4+5*(x-1));
        }
        const auto run=[&] {
            return solveHigher({"Projection",{c}},{"strip",{"u","v"},{},{}},plan,{{2,2}});
        };
        reject(run,"consistent initial values");
        plan.restarting=true;
        const auto r=run();
        expect(r.solution.frames.size()==3,"Projected restart times.");
        for (const auto& frame:r.solution.frames) for (Id j=0;j<space.points.size();++j) {
            const double value=plan.initial[0][j];
            near(frame.values[0][j],value);
            near(frame.values[1][j],value*value);
        }
    }
}

void quaternion() {
    // Left multiplication by i as a real-coordinate reaction. Two copies
    // of the rotating pair share the same quadratic spatial operator.
    auto c=strip();
    Field q;
    q.name="Q";
    q.physics="equation";
    q.type=FieldType::Algebra;
    q.width=4;
    q.algebra="H";
    q.unit="1";
    q.sourceUnit="1/s";
    q.initial={1,0,1,0};
    q.capacity={{1},"1"};
    c.fields={q};
    c.equations={{"Q","",1,"0.1","-Q_2"},{"Q","",2,"0.1","Q_1"},
                 {"Q","",3,"0.1","-Q_4"},{"Q","",4,"0.1","Q_3"}};
    StudyPlan plan;
    auto& a=plan.adaptive.emplace();
    a.outputTimes={.25,.5,.75};
    a.rtol=1e-8;
    a.atol={1e-10};
    const auto sim=solveHigher({"Rotation",{c}},{"strip",{"Q"},{},{}},plan,{{2}});
    expect(sim.solution.frames.size()==5,"Algebra-valued time grid.");
    for (const auto& frame:sim.solution.frames) {
        expect(frame.values.size()==4,"Expected four independent coordinate blocks.");
        for (Id j=0;j<4;++j) {
            expect(frame.values[j].size()==15,"Algebra coordinate lost an edge node.");
            for (double v:frame.values[j]) near(v,j%2?std::sin(frame.time):std::cos(frame.time),1.e-6);
        }
    }
}

void capacitor() {
    Component c;
    c.name="gap";
    c.mesh={3,{{0,0,0},{1,0,0},{1,1,0},{0,1,0},{0,0,1},{1,0,1},{1,1,1},{0,1,1}},
            {{{0,1,2,6},1},{{0,2,3,6},1},{{0,3,7,6},1},{{0,7,4,6},1},{{0,4,5,6},1},{{0,5,1,6},1}},
            {{{0,2,1},3},{{0,3,2},3},{{0,7,3},1},{{0,4,7},1},{{0,5,4},3},{{0,1,5},3},
             {{1,2,6},2},{{2,3,6},3},{{3,7,6},3},{{7,4,6},3},{{4,5,6},3},{{5,1,6},2}},{}};
    c.selections={{"all",Entity::Region,{1},{}},{"left",Entity::Boundary,{1},{}},
                  {"right",Entity::Boundary,{2},{}}};
    c.materials={{"solid","all",{}}};
    addPhysics(c,{"electrostatics","phi",{{"permittivity","1"},{"charge_density","16"}}});
    c.conditions={{"phi","left","fixed",{{10},"V"},{},{}},{"phi","right","fixed",{{0},"V"},{},{}}};
    const auto r=solveHigher({"Capacitor",{c}},{"gap",{"phi"},{},{}},{},{{2}});
    const auto& f=r.solution.final.fields[0];
    const auto space=buildSpace(c,domainSupport(c,Entity::Region,""),2);
    near(average(space,f.values),19./3,2e-12);
    expect(f.values.size()==27 && f.cells.size()==6,"Six-tet edge layout.");
    for (Id i=0;i<f.values.size();++i) {
        const double x=f.points[i][0];
        near(f.values[i],(10+8*x)*(1-x),2e-12);
    }
    near(f.integratedSource,16,2.e-12);
    near(f.faceFlux.at(2)[3]+f.faceFlux.at(3)[3],-2.,2.e-12);
    near(f.faceFlux.at(0)[0]+f.faceFlux.at(5)[0],18.,2.e-12);
    for (const auto& face:f.faceFlux)
        near(face[0]+face[1]+face[2]+face[3],16./6,2.e-12);
}

void nonlinearTangent() {
    // Include gradient-driven sources, feedback, Joule power and a
    // nonlinear Robin load. Exercise test and trial spaces of unequal order.
    auto c=strip();
    addPhysics(c,{"electric_currents","V",{{"conductivity","1+T*T"}}});
    addPhysics(c,{"heat_transfer","T",{{"conductivity","1.5"},{"source","V_y*T+T_x*T_x"}}});
    c.couplings={{"joule_heating","V","T"},{"temperature_feedback","T","V"}};
    c.conditions={{"V","lead","fixed",{{},"V"},{},{},"1+y*y",{}},
                  {"V","ground","fixed",{{0},"V"},{},{}},
                  {"T","wall","robin",{{},"K"},{{},"W/(m^2*K)"},{},"1+V","2+T*T"}};
    const Model model{"Feedback",{c}};
    const SystemStudy study{"strip",{"V","T"},{},{}};
    const Discretization config{{2,1},{},8};
    using State=std::vector<std::vector<double>>;
    State state{std::vector<double>(15),std::vector<double>(6)};
    std::vector<double> direction(21),product(21);
    Id k=0;
    for (auto& field:state) for (auto& v:field) {
        direction[k]=std::sin(double(k)+.8);
        v=std::cos(.13*k++);
    }
    const auto lin=linearizeHigher(model,study,config,state,[&](Id i,Id j,double a){
        product.at(i)+=a*direction.at(j);
    });
    expect(lin.state.size()==21 && lin.fixed.size()==21,"Missing assembled state.");
    const auto perturb=[&](double factor) {
        State at=state;
        Id offset=0;
        for (auto& field:at) for (auto& v:field) v+=factor*direction[offset++];
        return linearizeHigher(model,study,config,at,{});
    };
    const double h=1e-5;
    const auto plus=perturb(h),minus=perturb(-h);
    for (Id i=0;i<product.size();++i) {
        if (lin.fixed[i]) {
            near(lin.residual[i],0);
            near(product[i],direction[i]);
            near(plus.state[i],minus.state[i]);
        } else near(product[i],(plus.residual[i]-minus.residual[i])/(2*h),2e-8);
    }
}

void gatedTransfer() {
    auto c=strip();
    addPhysics(c,{"transport_diluted_species","A",{{"selection","first"},{"initial","1"},{"diffusivity","1"}}});
    addPhysics(c,{"transport_diluted_species","B",{{"selection","second"},{"initial","0"},{"diffusivity","1"}}});
    addPhysics(c,{"membrane_transport","gate",{{"selection","joint"},{"unit","1"},{"initial","0"}}});
    c.kinetics={{"gate","2-2*gate",false}};
    c.transfers={{"joint","A","B","gate*(A-B)","mol/(m^2*s)"}};
    StudyPlan plan;
    plan.fixed.emplace().step=.125;
    const auto solve=[&]{
        return solveHigher({"Membrane",{c}},{"strip",{"A","B","gate"},{},{}},plan,{{2,1,2}});
    };
    for (int flip=0;flip<2;++flip) {
        const auto r=solve();
        for (Id i=0;i<r.solution.frames.size();++i) {
            const auto& f=r.solution.frames[i];
            near(f.stored[0]+f.stored[1],.5);
            near(f.exchange[0]+f.exchange[1],0);
            expect(f.values.at(2).size()==3,"Missing gate edge node.");
            for (double v:f.values.at(2)) near(v,1-std::pow(.8,double(i)));
        }
        expect(r.solution.frames.back().stored[1]>0.05,"Missing membrane transport.");
        std::swap(c.mesh.interfaces[0].nodes[0],c.mesh.interfaces[0].nodes[1]);
    }
}

void resistiveJoint() {
    auto c=strip();
    addPhysics(c,{"electric_currents","Va",{{"selection","first"},{"conductivity","2"}}});
    addPhysics(c,{"electric_currents","Vb",{{"selection","second"},{"conductivity","2"}}});
    addPhysics(c,{"heat_transfer","T",{{"conductivity","0.5"},{"initial","300"}}});
    c.couplings={{"joule_heating","Va","T"},{"joule_heating","Vb","T"}};
    c.conditions={{"Va","lead","fixed",{{4},"V"},{},{}},
                  {"Vb","ground","fixed",{{0},"V"},{},{}},
                  {"T","lead","fixed",{{300},"K"},{},{}},
                  {"T","ground","fixed",{{300},"K"},{},{}}};
    c.transfers={{"joint","Va","Vb","Va-Vb","A/m^2"}};
    const auto solved=solveHigher({"Resistor",{c}},{"strip",{"Va","Vb","T"},{},{}},{},{{1,2,2}});
    const auto& T=solved.solution.final.fields.at(2);
    near(T.jouleBulk,2);
    near(T.jouleContact,2);
    near(std::accumulate(T.reactions.begin(),T.reactions.end(),0.),-4);
    near(T.balance,0);
    const auto& Va=solved.solution.final.fields[0];
    const auto& Vb=solved.solution.final.fields[1];
    near(*std::min_element(Va.values.begin(),Va.values.end()),3);
    near(*std::max_element(Vb.values.begin(),Vb.values.end()),1);
}
} // namespace
int main() {
    try {
        exactQuadratic();
        curvedPatch();
        storage();
        mixedSpecies();
        meanTrigger();
        constrainedRestart();
        quaternion();
        capacitor();
        nonlinearTangent();
        gatedTransfer();
        resistiveJoint();
        std::cout << checks << " higher-order study checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "After " << checks << " checks: " << e.what() << '\n';
        return 1;
    }
}
