#include "penta/interfaces.hpp"
#include "penta/physics.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>

namespace {
using namespace penta::mp;
using Id=std::size_t;

void require(bool ok,const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}
void close(double got,double expected,double tol=1e-8) {
    if (!(std::abs(got-expected)<=tol*(1+std::abs(expected))))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(got));
}
void rejects(auto fn,const std::string& why) {
    try { fn(); }
    catch (const std::exception& e) {
        if (std::string(e.what()).find(why)!=std::string::npos) return;
        throw std::runtime_error("Expected '"+why+"', got '"+e.what()+"'.");
    }
    throw std::runtime_error("Missing rejection for "+why);
}

Component strip() {
    Component c;
    c.name="strip";
    c.lengthUnit="mm";
    c.thickness={{500},"mm"};
    c.mesh={2,{{0,0},{1000,0},{2000,0},{0,1000},{1000,1000},{2000,1000}},
            {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
            {{{0,3},1},{{2,5},2},{{0,1},3},{{1,2},3},{{3,4},3},{{4,5},3}},
            {{{4,1},4}}};
    c.selections={{"left",Entity::Region,{1},{}},{"right",Entity::Region,{2},{}},
                  {"inlet",Entity::Boundary,{1},{}},{"outlet",Entity::Boundary,{2},{}},
                  {"joint",Entity::Interface,{4},std::array<double,6>{1000,0,0,1000,1000,0}}};
    c.materials={{"one","left",{}},{"two","right",{}}};
    return c;
}

Field field(const std::string& name,const std::string& selection) {
    Field f;
    f.name=name; f.selection=selection; f.physics="heat"; f.unit="K";
    return f;
}
Condition condition(const std::string& name,const std::string& where,const std::string& kind,
                    const Quantity& q) {
    Condition bc;
    bc.field=name; bc.selection=where; bc.type=kind; bc.value=q;
    return bc;
}

Component conductive() {
    auto c=strip();
    c.materials[0].properties={{"thermal_conductivity",{{2000},"mW/(m*K)"}}};
    c.materials[1].properties={{"conductivity",{{4},"W/(m*K)"}}};
    c.fields={field("Ta","left"),field("Tb","right")};
    c.conditions={condition("Ta","inlet","fixed",{{330},"K"}),
                  condition("Tb","outlet","fixed",{{290},"K"})};
    c.parameters={{"contact",800,"mW/(m^2*K)"}};
    c.transfers={{"joint","Ta","Tb","contact*(Ta-Tb)","W/m^2"}};
    return c;
}

const SystemStudy steady{"strip",{"Ta","Tb"},{},{}};

void series() {
    auto coverage=strip();
    coverage.fields={field("Ta","left"),field("Tb","right")};
    require(needsDomains(coverage,steady),"Restricted volume fields missed.");
    coverage.selections.push_back({"whole",Entity::Region,{1,2},{}});
    for (auto& f:coverage.fields) f.selection="whole";
    require(!needsDomains(coverage,steady),"Full supports changed the shared solver.");
    auto c=conductive();
    require(needsDomains(c,steady),"Transfer missed.");
    rejects([&]{compile({"contact",{c}},{"strip","Ta",{}});},"solveDomains");
    // Thermal resistance per area = 1/2 + 1/0.8 + 1/4 = 2. At 40 K bias
    // this gives a 20 W/m² flux, 10 W total, and a 25 K interface drop.
    for (int reverse=0; reverse<2; ++reverse) {
        if (reverse) {
            std::swap(c.mesh.interfaces[0].nodes[0],c.mesh.interfaces[0].nodes[1]);
            std::reverse(c.mesh.cells.begin(),c.mesh.cells.end());
            c.transfers={{"joint","Tb","Ta","1000*contact*(Tb-Ta)","mW/m^2"}};
        }
        const auto r=solveDomains({"conductive",{c}},steady);
        require(r.frames.empty() && r.steps==0,"Unexpected time history.");
        require(r.final.fields.size()==2 && r.final.iterations==1,"Expected one linear Newton update.");
        const auto& a=r.final.fields.at(0);
        const auto& b=r.final.fields.at(1);
        const auto left=domainSupport(c,Entity::Region,"left");
        const auto right=domainSupport(c,Entity::Region,"right");
        const auto side=domainSupport(c,Entity::Interface,"joint");
        require(a.points==left.points && b.points==right.points,"Changed restricted connectivity.");
        close(a.measure,0.5);
        close(b.measure,0.5);
        close(side.measure,0.5);
        close(average(left,a.values),325);
        close(average(right,b.values),292.5);
        for (double j:jump(left,right,side,a.values,b.values)) close(j,25);
        close(outwardFlux(left,side,a.flux),10);
        close(outwardFlux(right,side,b.flux),-10);
        close(std::accumulate(a.reactions.begin(),a.reactions.end(),0.),10);
        close(std::accumulate(b.reactions.begin(),b.reactions.end(),0.),-10);
        close(a.balance,0);
        close(b.balance,0);
    }
}

void loads() {
    // Manufactured T=300+2*x+3*t. With capacity 5 the volume source
    // supplies 15 and the flux into the right end is 4 W/m².
    auto c=strip();
    for (auto& mat:c.materials)
        mat.properties={{"conductivity",{{2},"W/(m*K)"}},{"heat_source",{{15},"W/m^3"}},
                        {"T_capacity",{{5},"J/(m^3*K)"}}};
    auto u=field("T","");
    u.initialExpression="base+2*x+3*t";
    c.fields={u};
    c.parameters={{"base",300,"K"}};
    auto left=condition("T","inlet","fixed",{{},"K"});
    left.valueLaw="base+2*x+3*t";
    for (bool robin:{false,true}) {
        auto right=condition("T","outlet","flux",{{},"W/m^2"});
        right.valueLaw="4+base+2*x+3*t-T";
        if (robin) {
            right.type="robin";
            right.value.unit="K";
            right.valueLaw="base+2*x+3*t+4/(1+t)";
            right.coefficient.unit="W/(m^2*K)";
            right.coefficientLaw="1+t";
        }
        c.conditions={left,right};
        const auto r=solveDomains({"load",{c}},{"strip",{"T"},{},{}},
                                  TimeOptions{1,2,0.21,TimeMethod::BDF2,5,2});
        require(r.steps==5 && r.frames.size()==4,"Incorrect sample cadence.");
        const auto& temp=r.final.fields.at(0);
        for (const auto& f:r.frames) {
            for (Id i=0;i<temp.points.size();++i)
                close(f.values[0][i],300+2*temp.points[i][0]+3*f.time,1e-11);
            close(f.stored[0],5*(302+3*f.time));
            close(f.balance[0],0);
        }
        close(r.frames.at(1).time,1.4);
        close(r.frames.back().time,2);
        close(temp.integratedSource,15);
        close(std::accumulate(temp.reactions.begin(),temp.reactions.end(),0.),-2);
    }
}

Component membrane() {
    auto c=strip();
    auto u=field("u","left");
    u.physics="equation"; u.unit="mol/m^3"; u.sourceUnit="mol/(m^3*s)";
    u.capacity={{1},"1"}; u.initial={1};
    auto v=u;
    v.name="v"; v.selection="right"; v.initial={0};
    auto s=v;
    s.name="s"; s.selection="joint"; s.location=Entity::Interface;
    s.unit="mol/m^2"; s.sourceUnit="mol/(m^2*s)";
    auto g=s;
    g.name="gate"; g.unit="1"; g.sourceUnit="1/s";
    auto z=g;
    z.name="gap"; z.initial={1}; z.capacity={};
    c.fields={u,v,s,g,z};
    c.kinetics={{"gate","gap-gate",false},{"gap","gap-(u-v)",true}};
    c.equations={{"u","",0,"1",""},{"v","",0,"0.5",""},{"s","",0,"0.2",""}};
    c.transfers={{"joint","u","v","(0.1+gate)*gap","mol/(m^2*s)"},
                 {"joint","s","v","s","mol/(m^2*s)"}};
    c.exchanges={{"u","s","0.2*u*(1-s)","mol/(m^2*s)"}};
    return c;
}
const SystemStudy dynamicStudy{"strip",{"u","v","s","gate","gap"},{},{}};
const TimeOptions times{0,0.5,0.05,TimeMethod::BDF2,10,1};

void dynamics() {
    const auto c=membrane();
    const auto left=domainSupport(c,Entity::Region,"left");
    const auto right=domainSupport(c,Entity::Region,"right");
    const auto side=domainSupport(c,Entity::Interface,"joint");
    for (auto method:{TimeMethod::BackwardEuler,TimeMethod::BDF2}) {
        auto schedule=times;
        schedule.method=method;
        const auto r=solveDomains({"transport",{c}},dynamicStudy,schedule);
        require(r.frames.size()==11 && r.steps==10,"Missing kinetic history.");
        for (Id k=0;k<r.frames.size();++k) {
            const auto& f=r.frames[k];
            close(f.stored[0]+f.stored[1]+f.stored[2],0.5,1e-10);
            close(f.stored[4],0);
            close(std::accumulate(f.exchange.begin(),f.exchange.end(),0.),0,1e-13);
            for (double defect:f.balance) close(defect,0);
            const auto du=jump(left,right,side,f.values[0],f.values[1]);
            const auto u=trace(left,side,f.values[0]);
            double transfer=0,adsorb=0,release=0;
            for (Id i=0;i<du.size();++i) {
                const double s=f.values[2][i],g=f.values[3][i];
                close(f.values[4][i],du[i]);
                transfer+=side.weights[i]*(0.1+g)*du[i];
                adsorb+=side.weights[i]*0.2*u[i]*(1-s);
                release+=side.weights[i]*s;
                if (k) {
                    const double prev=r.frames[k-1].values[3][i];
                    double derivative=(g-prev)/schedule.step;
                    if (method==TimeMethod::BDF2 && k>1)
                        derivative=(3*g-4*prev+r.frames[k-2].values[3][i])/(2*schedule.step);
                    close(derivative,du[i]-g);
                }
            }
            close(f.exchange[0],-transfer-adsorb);
            close(f.exchange[1],transfer+release);
            close(f.exchange[2],adsorb-release);
        }
        const auto& final=r.frames.back();
        require(final.stored[1]>0 && final.stored[2]>0 && final.stored[3]>0,"No membrane dynamics.");
        for (Id j=0;j<5;++j) require(r.final.fields.at(j).values==final.values[j],"Wrong final frame.");
    }
}

void powerSplit() {
    auto c=strip();
    addPhysics(c,{"electric_currents","Va",{{"selection","left"},{"conductivity","1"}}});
    addPhysics(c,{"electric_currents","Vb",{{"selection","right"},{"conductivity","1"}}});
    addPhysics(c,{"heat_transfer","Ta",{{"selection","left"},{"conductivity","1"}}});
    addPhysics(c,{"heat_transfer","Tb",{{"selection","right"},{"conductivity","1"}}});
    c.conditions={condition("Va","inlet","fixed",{{3},"V"}),
                  condition("Vb","outlet","fixed",{{0},"V"}),
                  condition("Ta","inlet","fixed",{{300},"K"}),
                  condition("Tb","outlet","fixed",{{300},"K"})};
    c.transfers={{"joint","Va","Vb","Va-Vb","A/m^2"}};
    c.couplings={{"joule_heating","Va","Ta"},{"joule_heating","Vb","Tb"}};
    const SystemStudy study{"strip",{"Tb","Va","Ta","Vb"},{},{}};
    const auto solve=[&]{return solveDomains({"Split sinks",{c}},study);};
    // Each half receives 0.5 W in bulk and half of the contact's 0.5 W.
    // Reversing both the transfer direction and sign preserves that result.
    for (int order=0;order<2;++order) {
        const auto result=solve();
        for (Id i:{0,2}) {
            const auto& h=result.final.fields.at(i);
            close(h.jouleBulk,0.5);
            close(h.jouleContact,0.25);
            close(std::accumulate(h.reactions.begin(),h.reactions.end(),0.),-0.75);
            close(h.balance,0);
        }
        c.transfers={{"joint","Vb","Va","Vb-Va","A/m^2"}};
    }
    c.couplings.push_back(c.couplings.front());
    rejects(solve,"Repeated field coupling");
    c.couplings.back()={"temperature_feedback","Ta","Va"};
    rejects(solve,"conductivity to depend on temperature");
    c.couplings.resize(1);
    rejects(solve,"both electrical sides");

    auto r=strip();
    addPhysics(r,{"chemical_reaction","A",{{"selection","left"},{"initial","1"}}});
    addPhysics(r,{"chemical_reaction","B",{{"selection","right"}}});
    r.reactions={{{"A","B"},{-1,1},"A","mol/(m^3*s)"}};
    const auto react=[&]{return solveDomains({"Cross-support",{r}},{"strip",{"A","B"},{},{}});};
    rejects(react,"share a support");
    r.reactions[0].stoichiometry[1]=0;
    rejects(react,"nonzero finite stoichiometry");
}

void failures() {
    auto requireBad=[](auto modify,const std::string& why) {
        auto c=membrane();
        modify(c);
        rejects([&]{ solveDomains({"bad",{c}},dynamicStudy,times); },why);
    };
    requireBad([](auto& c){c.fields[1].selection="left";},"opposite sides");
    requireBad([](auto& c){c.fields[4].initial={0};},"consistent initial");
    requireBad([](auto& c){c.fields[4].capacity={{1},"1"};},"capacity");
    requireBad([](auto& c){c.equations[0].source="v";},"no trace");
    requireBad([](auto& c){c.transfers[0].to="gate"; c.transfers[0].from="gap";},"transfer endpoints");
    requireBad([](auto& c){c.equations[1].field="gate";},"both kinetics");
    requireBad([](auto& c){c.conditions={condition("u","outlet","insulated",{})};},"outside");
    requireBad([](auto& c){c.transfers[0].unit="K";},"unit");
    // Zero data satisfy all residuals here, but neither system has a
    // unique continuation. Verify the rank checks at immediate convergence.
    auto floating=conductive();
    floating.conditions.clear();
    rejects([&]{solveDomains({"floating",{floating}},steady);},"Unanchored domain block");
    requireBad([](auto& c){
        c.fields[0].initial={0};
        c.fields[4].initial={0};
        c.kinetics[1].formula="u-v";
    },"Singular local algebraic constraints");
    const Model model{"membrane",{membrane()}};
    auto partial=dynamicStudy;
    partial.fields={"u","v","s"};
    rejects([&]{solveDomains(model,partial,times);},"gate");
    auto limited=dynamicStudy;
    limited.limits.maxDofs=13;
    rejects([&]{solveDomains(model,limited,times);},"DOF limit");
    limited=dynamicStudy;
    limited.limits.maxBytes=256;
    rejects([&]{solveDomains(model,limited,times);},"memory budget");
    auto schedule=times;
    schedule.maxSteps=3;
    rejects([&]{solveDomains(model,dynamicStudy,schedule);},"step limit");
    struct Cancel {};
    int polls=0;
    try {solveDomains(model,dynamicStudy,times,[&]{ if (++polls==8) throw Cancel{}; });}
    catch (const Cancel&) {return;}
    throw std::runtime_error("Expected cancellation propagation.");
}
} // namespace

int main() {
    try {
        series();
        loads();
        dynamics();
        powerSplit();
        failures();
        std::cout<<"Coupled interface and distributed state checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
