#include "penta/evolution.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp;
int checks=0;
void near(double value,double expected,double tolerance=1e-10) {
    ++checks;
    if (!(std::abs(value-expected)<=tolerance))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(value));
}
template<class F> void rejects(F fn,std::string_view why) {
    ++checks;
    try { fn(); }
    catch (const std::exception& e) {
        if (std::string_view(e.what()).find(why)!=std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Missing diagnostic containing "+std::string(why));
}

Model film() {
    Component c;
    c.name="box";
    c.lengthUnit="mm";
    c.mesh={2,{{0,0},{1000,0},{1000,1000},{0,1000}},
        {{{0,1,2},1},{{0,2,3},2}},{{{0,1},1},{{1,2},1},{{2,3},2},{{3,0},1}},{{{0,2},1}}};
    c.selections={{"a",Entity::Region,{1},{}},{"b",Entity::Region,{2},{}},{"top",Entity::Boundary,{2},{}}};
    c.materials={{"first","a",{{"u_capacity",{{2},"1"}}}},{"second","b",{}}};
    Field u;
    u.name="u"; u.physics="equation"; u.unit="mol/m^3"; u.sourceUnit="mol/(m^3*s)";
    u.initialExpression="1+x+t"; u.capacity={{1},"1"};
    Field s;
    s.name="s"; s.physics="equation"; s.unit="mol/m^2"; s.sourceUnit="mol/(m^2*s)";
    s.initialExpression="2*y+t"; s.capacity={{1},"1"};
    s.location=Entity::Boundary; s.selection="top";
    c.fields={u,s};
    c.equations={{"u","",0,"1+t","t*u+u_y"},{"s","",0,"1/5","t+s*u"}};
    c.exchanges={{"u","s","1000*(u*u-s+t)","mmol/(m^2*s)"}};
    return {"test",{c}};
}
const SystemStudy all{"box",{"u","s"},{},{}};
const TimeOptions timeline{1,1.1,0.02,TimeMethod::BDF2,100,2};
void laws() {
    const auto p=compileTransient(film(),all,timeline); // temporary host is gone
    near(p.capacity[0][0],2);
    near(p.capacity[0][1],1);
    near(p.volume.initial[0].at(0),2);
    near(p.volume.initial[0].at(1),3);
    const auto& surface=p.surfaces.at(0);
    near(surface.diffusion,0.2);
    near(surface.initial.at(0),3);
    near(surface.initial.at(1),3);
    SurfaceResponse r;
    surface.law(1.25,{},3,std::array<double,1>{2},r);
    near(r.source,7.25);
    near(r.exchange,2.25);
    near(r.sourceSurface,2);
    near(r.sourceVolume.at(0),3);
    near(r.exchangeVolume.at(0),4);
    near(r.exchangeSurface,-1);
    std::vector<Response> out(1);
    p.law(1.25,0,{},std::array<Sample,1>{{{2,{1,4}}}},out);
    near(out[0].source,6.5);
    near(out[0].flux[1],-9);
    near(out[0].jac[0].sourceValue,1.25);
    near(out[0].jac[0].sourceGradient[1],1);
    near(out[0].jac[0].fluxGradient[4],-2.25);
    const auto solved=solveTransient(p);
    near(static_cast<double>(solved.frames.size()),4);
    near(solved.frames[1].time,1.04);
    near(solved.frames.back().time,1.1);
    for (const auto& frame:solved.frames) {
        near(frame.exchange[0]+frame.exchange[1],0);
        near(frame.balance[0],0,1e-7);
        near(frame.balance[1],0,1e-7);
    }
}
void invalid() {
    auto m=film();
    auto& c=m.components[0];
    auto run=[&]{compileTransient(m,all,timeline);};
    rejects([&]{compileSystem(m,all);},"transient");
    rejects([&]{compileTransient(m,{"box",{"u"},{},{}},timeline);},"both fields");
    rejects([&]{compileTransient(m,{"box",{"s","u"},{},{}},timeline);},"region fields first");
    c.exchanges[0].unit="W";
    rejects(run,"Incompatible");
    c.exchanges[0].unit="mol/(m^2*s)";
    c.exchanges.push_back(c.exchanges[0]);
    rejects(run,"one exchange");
    c.exchanges.pop_back();
    c.fields[1].capacity={{0},"1"};
    rejects(run,"positive");
    c.fields[1].capacity={{1},"1"};
    c.fields[0].capacity={{1},"K"};
    rejects(run,"Incompatible");
    c.fields[0].capacity={};
    rejects(run,"capacity");
    c.fields[0].capacity={{1},"1"};
    c.fields[0].initialExpression="z";
    rejects(run,"Unknown symbol");
    c.fields[0].initialExpression="x";
    c.equations[1].diffusion="s";
    rejects(run,"Unknown symbol");
}
}
int main() {
    try {
        laws();
        invalid();
        std::cout<<checks<<" transient model checks passed\n";
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
