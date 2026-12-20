#include "penta/moving_restart.hpp"
#include "penta/interfaces.hpp"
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
void near(double value,double expected,double tolerance=2.e-12) {
    ++checks;
    if (!(std::abs(value-expected)<=tolerance)) {
        std::cerr<<"Expected "<<expected<<", got "<<value<<"\n";
        throw std::runtime_error("Moving mesh mismatch.");
    }
}
void rejects(auto action) {
    ++checks;
    try {action();} catch (const std::exception&) {return;}
    throw std::runtime_error("Invalid mesh motion was accepted.");
}
Component square() {
    Component c;
    c.mesh={2,{{0,0},{1,0},{1,1},{0,1},{.5,.5}},
        {{{0,1,4}},{{1,2,4}},{{2,3,4}},{{3,0,4}}},
        {{{0,1},1},{{1,2},2},{{2,3},3},{{3,0},4}},{}};
    c.selections={{"top",Entity::Boundary,{},{{0,1,0,1,1,0}}},{"right",Entity::Boundary,{2},{}}};
    return c;
}
Component tet() {
    Component c;
    c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{.25,.25,.25}},
        {{{0,1,2,4}},{{1,2,3,4}},{{0,1,3,4}},{{0,2,3,4}}},
        {{{1,2,3},1},{{0,2,3},2},{{0,1,3},3},{{0,1,2},4}},{}};
    return c;
}
void affine(Component c) {
    const int d=c.mesh.dimension;
    for (auto& p:c.mesh.vertices) for (auto& x:p) x*=1000;
    c.lengthUnit="mm";
    if (d==2) {
        c.thickness={{2},"mm"};
        c.selections[0].box=std::array<double,6>{0,1000,0,1000,1000,0};
    }
    const auto reference=buildSpace(c,domainSupport(c,Entity::Region,""),2);
    for (auto method:{"laplace","elastic"}) {
        MotionStudy m;
        m.method=method;
        auto law=[=](const Point& x,double time) {
            return Point{(.05+.2*x[0]+.1*x[1])*time,.3*time*x[1],d==3?-.2*time*x[2]:0.};
        };
        m.boundaries={{"",{},law,{}}};
        auto zero=moveMesh(c,m,0);
        auto a=moveMesh(c,m,.25);
        auto b=moveMesh(c,m,1,&a.component,.25);
        const double ratio=1.2*1.3*(d==3?.8:1.);
        near(b.measure,reference.measure*ratio);
        near(b.previousMeasure,a.measure);
        near(b.minJacobian,ratio);
        near(b.sweptVolume,b.measure-a.measure);
        near(b.gclError,0.);
        expect(b.minQuality>0 && b.minQuality<=1 && !b.needsRemesh,"Invalid quality.");
        expect(b.component.mesh.midpoints.empty(),"Affine motion should preserve affine geometry.");
        for (Id j=0;j<reference.points.size();++j) for (int i=0;i<3;++i) {
            near(zero.p2Velocity.at(j)[i],0.);
            const double u=law(reference.points[j],1)[i];
            near(b.p2Velocity.at(j)[i],u);
            near(b.p2Displacement.at(j)[i],u);
            near(b.p2.points.at(j)[i],reference.points[j][i]+u);
        }
        for (Id j=0;j<c.mesh.vertices.size();++j) for (int i=0;i<3;++i) {
            near(b.velocity[j][i],b.displacement[j][i]);
            near(b.displacement[j][i],.001*(b.component.mesh.vertices[j][i]-c.mesh.vertices[j][i]));
        }
        if (d==2) expect(select(b.component.mesh,b.component.selections[0])==std::vector<Id>{2},
                         "Moved box selection lost its facet.");
        std::cout<<d<<"D "<<method<<" geometric conservation error "<<b.gclError<<"\n";
    }
}
void curved() {
    auto c=square();
    const auto s=buildSpace(c,domainSupport(c,Entity::Region,""),2);
    MotionStudy m;
    m.boundaries={{"top",{},{},{}}};
    auto& prescribed=m.boundaries[0].p2Displacement;
    prescribed.resize(s.points.size());
    prescribed[s.edges.at({2,3})][1]=.1;
    auto out=moveMesh(c,m,2.);
    near(out.measure,1+.2/3.);
    near(out.component.mesh.midpoints.at({2,3})[1],1.1);
    near(out.p2Velocity.at(s.edges.at({2,3}))[1],.05);
    near(out.gclError,0);
    near(out.sweptVolume,.2/3);
    for (auto q:{0,1,2,3}) near(out.displacement[q][1],0);
    m.boundaries={{"top",{0,.04},{},{}}};
    auto lifted=moveMesh(c,m,1.);
    near(lifted.displacement.at(2)[1],.04);
    near(lifted.displacement.at(1)[1],0.);
}
void remesh(Component c,bool curved) {
    const int d=c.mesh.dimension;
    MotionStudy m;
    if (curved) c.mesh.midpoints[{0,1}]={.5,-.05};
    m.boundaries={{"",{},[](const Point& p,double t){return Point{.2*p[0]*t,0,0};},{}}};
    const auto first=moveMesh(c,m,1);
    const auto& current=first.component;
    std::vector<RemeshField> data={{Entity::Region,"",{}},{Entity::Boundary,d==2?"top":"",{}}};
    for (auto& field:data) for (const auto& p:movingSpace(current,field.location,field.selection).points)
        field.values.push_back(1+2*p[0]+.3*p[1]);
    const auto unchanged=remeshMoving(first,m,data);
    expect(!unchanged.remeshed && data[0].values==unchanged.fields[0].values,"Unrequested remesh.");
    m.remeshQuality=1;
    const auto requested=moveMesh(c,m,1);
    expect(requested.needsRemesh,"Missed remesh request.");
    auto refined=remeshMoving(requested,m,data,{},&c);
    expect(refined.remeshed && refined.component.mesh.cells.size()>c.mesh.cells.size(),"No refinement.");
    for (Id j=0;j<data.size();++j) near(refined.after.at(j),refined.before.at(j));
    auto next=moveMesh(refined.reference,m,1.25,&refined.component,1);
    near(next.measure,first.measure*1.25/1.2);
    near(next.gclError,0.);
    if (!curved) {
        auto improved=remeshMoving(requested,m,data);
        const auto bulk=domainSupport(improved.component,Entity::Region,"");
        for (Id i=0;i<bulk.points.size();++i)
            near(improved.fields[0].values.at(i),1+2*bulk.points[i][0]+.3*bulk.points[i][1]);
        for (Id j=0;j<data.size();++j) near(improved.after.at(j),improved.before.at(j));
    }
    m.limits.maxCells=c.mesh.cells.size();
    rejects([&]{remeshMoving(requested,m,data);});
}
void disconnected() {
    // Refining a curved edge changes its quadrature slightly. Global
    // conservation alone would allow leakage onto the isolated edge.
    Component c;
    c.mesh={2,{{0,0},{1,0},{0,1},{2,0},{3,0},{2,1}},
            {{{0,1,2}},{{3,4,5}}},
            {{{0,1},1},{{1,2},2},{{0,2},2},{{3,4},1},{{4,5},2},{{3,5},2}},{}};
    c.mesh.midpoints[{0,1}]={.5,-.2};
    c.selections={{"membranes",Entity::Boundary,{1},{}}};
    MotionStudy m;
    m.remeshQuality=1;
    const auto before=moveMesh(c,m,1);
    const auto coarse=movingSpace(c,Entity::Boundary,"membranes");
    RemeshField f{Entity::Boundary,"membranes",{}};
    for (auto p:coarse.points) f.values.push_back(p[0]<2?1.:0.);
    const auto next=remeshMoving(before,m,std::array{f},{},&c);
    const auto fine=movingSpace(next.component,Entity::Boundary,"membranes");
    expect(next.remeshed,"Expected refinement of both cells.");
    near(next.before[0],next.after[0]);
    for (Id i=0;i<fine.points.size();++i) if (fine.points[i][0]>=2.)
        near(next.fields[0].values[i],0.,0.);
}

void restart(Component reference,Id limit) {
    if (reference.mesh.dimension==2) reference.mesh.midpoints[{0,1}]={.5,-.03};
    const auto original=reference;
    MotionStudy m;
    m.remeshQuality=1;
    m.boundaries={{"",{},[](const Point& p,double t) {
        return Point{t*t*p[0]*.12,.05*t*p[1],.03*t*p[2]};
    },{}}};
    const std::array<double,4> times{0,.2,.5,.8};
    Component old;
    Id events=0;
    for (Id j=0;j<times.size();++j) {
        const auto now=moveMesh(reference,m,times[j],j?&old:nullptr,j?times[j-1]:0.);
        const auto saved=restoreMotion(original,m,std::span(times).first(j+1),limit);
        expect(saved.remeshes==events && saved.reference.mesh.vertices==reference.mesh.vertices &&
               saved.reference.mesh.midpoints==reference.mesh.midpoints,"Different material reference at restart.");
        const auto& frame=saved.accepted;
        expect(frame.p2.points==now.p2.points && frame.p2Velocity==now.p2Velocity &&
               frame.minJacobian==now.minJacobian && frame.gclError==now.gclError &&
               frame.needsRemesh==now.needsRemesh,"Motion replay advanced past a saved frame.");
        // A supplied P2 displacement skips all motion laws and smoothing.
        auto direct=m;
        direct.boundaries[0].profile=[](const Point&,double)->Point {
            throw std::runtime_error("Unexpected evaluation of the mesh motion law.");
        };
        const auto restored=restoreMesh(reference,direct,now.p2Displacement);
        expect(restored.p2.points==now.p2.points && restored.quality==now.quality &&
               restored.minJacobian==now.minJacobian,"Lost a geometry DOF on direct restart.");
        near(restored.sweptVolume,0.);
        near(restored.previousMeasure,now.measure);
        for (const auto& v:restored.p2Velocity) expect(v==Point{},"Nonzero speed without a prior geometry.");
        if (j+1==times.size()) break;
        if (now.needsRemesh && events<limit) {
            RemeshField field{Entity::Region,"",{}};
            for (const auto& p:now.p2.domain.points) field.values.push_back(1+p[0]);
            const std::array fields{field};
            auto step=remeshMoving(now,m,fields,{},&reference);
            auto resumed=remeshMoving(frame,m,fields,{},&saved.reference);
            expect(step.fields.at(0).values==resumed.fields.at(0).values,
                   "Different field transfer on pending remesh.");
            old=std::move(step.component);
            reference=std::move(step.reference);
            ++events;
        } else old=now.component;
    }
    expect(events==limit,"Incorrect restart refinement count.");
}

void invalid() {
    const auto c=square();
    MotionStudy m;
    rejects([&]{restoreMotion(c,m,std::array{0.,0.},1);});
    rejects([&]{restoreMotion(c,m,std::array{.1},1);});
    rejects([&]{restoreMesh(c,m,{});});
    auto v=moveMesh(c,m,0).p2Displacement;
    v[0][2]=1.;
    rejects([&]{restoreMesh(c,m,v);});
    v[0]={std::numeric_limits<double>::infinity(),0,0};
    rejects([&]{restoreMesh(c,m,v);});
    rejects([&]{moveMesh(c,m,1,nullptr,0,[]{throw std::runtime_error("cancel");});});
    rejects([&]{moveMesh(c,m,0,&c,0);});
    m.boundaries={{"top",{0,.1},{},{}},{"right",{0,.2},{},{}}};
    rejects([&]{moveMesh(c,m,1);});
    m.boundaries={{"missing",{},{},{}}};
    rejects([&]{moveMesh(c,m,1);});
    m.boundaries={{"",{},[](const Point& p,double){return Point{-2*p[0],0};},{}}};
    rejects([&]{moveMesh(c,m,1);});
    // Valid final rotation, but this straight step collapses at t=1/2.
    m.boundaries[0].profile=[](const Point& p,double){return Point{-2*p[0],-2*p[1]};};
    rejects([&]{moveMesh(c,m,1);});
    // Placement of the same final geometry at an accepted time has
    // no implied interpolation from an earlier, unrotated state.
    const auto rotated=moveMesh(c,m,1,nullptr,1);
    near(rotated.minJacobian,1.);
    near(rotated.sweptVolume,0.);
    near(rotated.gclError,0.);
    m.boundaries[0].profile=[](const Point& p,double){return Point{-.5*p[0],0};};
    m.minJacobian=.6;
    rejects([&]{moveMesh(c,m,1);});
    m.minJacobian=.1;
    m.limits.maxBytes=8;
    rejects([&]{moveMesh(c,m,1);});
    m.limits=Limits{};
    m.method="invalid";
    rejects([&]{moveMesh(c,m,1);});
    m.method="elastic"; m.poisson=.5;
    rejects([&]{moveMesh(c,m,1);});
    m.poisson=.2;
    auto other=c;
    std::swap(other.mesh.cells[0],other.mesh.cells[1]);
    rejects([&]{moveMesh(c,m,2,&other,1);});
}
}
int main() {
    try {
        affine(square()); affine(tet()); curved();
        for (bool bend:{false,true}) {remesh(square(),bend);remesh(tet(),bend);}
        for (Id n:{0,1,2}) {restart(square(),n); restart(tet(),n);}
        disconnected(); invalid();
        std::cout<<checks<<" moving mesh checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<"After "<<checks<<" checks: "<<e.what()<<"\n";
        return 1;
    }
}
