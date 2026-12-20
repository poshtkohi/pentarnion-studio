#include "penta/moving_transport.hpp"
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
void near(double x,double expected,double tol=1e-11) {
    ++checks;
    if (!(std::abs(x-expected)<=tol*(1+std::abs(expected)))) {
        std::cerr<<"Expected "<<expected<<", got "<<x<<"\n";
        throw std::runtime_error("Moving transport mismatch.");
    }
}
void rejects(auto fn) {
    ++checks;
    try {fn();} catch (const std::exception&) {return;}
    throw std::runtime_error("Invalid moving transport input was accepted.");
}
Component square() {
    Component c;
    c.mesh={2,{{0,0},{1,0},{1,1},{0,1}},
        {{{0,1,2}},{{0,2,3}}},
        {{{0,1},1},{{1,2},2},{{2,3},3},{{3,0},4}},{{{0,2},7}}};
    c.selections={{"line",Entity::Interface,{7},{}},{"bottom",Entity::Boundary,{1},{}}};
    return c;
}
Component tet() {
    Component c;
    c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},
        {{{0,1,2,3}}},
        {{{1,2,3},1},{{0,2,3},2},{{0,1,3},3},{{0,1,2},4}},{}};
    return c;
}
MovedMesh expand(const Component& c,double ratio) {
    MotionStudy m;
    m.boundaries={{"",{},[ratio](const Point& p,double){
        return Point{(ratio-1)*p[0],(ratio-1)*p[1],(ratio-1)*p[2]};},{}}};
    return moveMesh(c,m,1);
}
void dilution(Component c) {
    // Material transport under uniform dilation. Each coordinate must
    // dilute by the correct power of stretch, with no cross-talk.
    const int d=c.mesh.dimension;
    const double ratio=1.25;
    const auto now=expand(c,ratio);
    MotionTransport m;
    m.bulkValues={{1},{-.25},{0},{1.e-6},{3}};
    m.surfaceValues=m.bulkValues;
    m.bulk.diffusion=.2;
    m.membrane.diffusion=.05;
    auto out=moveTransport(c,now.component,m,.5);
    for (Id i=0;i<m.bulkValues.size();++i) {
        for (double v:out.bulkValues.at(i)) near(v,m.bulkValues[i][0]/std::pow(ratio,d));
        for (double v:out.surfaceValues.at(i)) near(v,m.surfaceValues[i][0]/std::pow(ratio,d-1));
        near(out.bulkBefore.at(i),out.bulkAfter.at(i));
        near(out.surfaceBefore.at(i),out.surfaceAfter.at(i));
        near(out.production.at(i),0.);
        near(out.exchange.at(i),0.);
        near(out.balance.at(i),0.);
    }
    // Include backward Euler source and reaction on a changing support.
    m.bulkValues={{1}};
    m.surfaceValues={{1}};
    m.bulk.source=.4;m.bulk.decay=.2;
    m.membrane.source=.7;m.membrane.decay=.3;
    out=moveTransport(c,now.component,m,.5);
    for (double v:out.bulkValues.at(0)) near(v,(std::pow(ratio,-d)+.2)/1.1);
    for (double v:out.surfaceValues.at(0)) near(v,(std::pow(ratio,1-d)+.35)/1.15);
    near(out.balance[0],0.);
    near(out.production[0],out.bulkAfter[0]+out.surfaceAfter[0]-out.bulkBefore[0]-out.surfaceBefore[0]);
}
void mixing(Component c) {
    c.mesh.midpoints[{0,1}]={.5,-.04};
    MotionTransport m;
    m.bulkValues={{.5,.4,.7,.8},{-.5,-.4,-.7,-.8}};
    m.surfaceValues={{.2,.4,.3,.2},{-.2,-.4,-.3,-.2}};
    m.bulk.diffusion=.03;
    m.membrane.diffusion=.08;
    m.bulk.relativeVelocity={.3,.04};
    m.membrane.profile=[](const Point& x){return Point{-x[1],x[0]};};
    m.adsorption=.3;
    m.desorption=.2;
    const auto start=c;
    for (int j=1;j<=6;++j) {
        auto next=expand(start,1+.01*j);
        auto out=moveTransport(c,next.component,m,.02);
        for (Id i=0;i<2;++i) {
            near(out.bulkBefore[i]-out.bulkAfter[i],out.exchange[i]);
            near(out.surfaceAfter[i]-out.surfaceBefore[i],out.exchange[i]);
            near(out.balance[i],0.);
        }
        expect(out.exchange[0]>0 && out.exchange[1]<0,"Wrong direction of exchange.");
        for (Id i=0;i<4;++i) {
            near(out.surfaceValues[0][i],-out.surfaceValues[1][i]);
            near(out.bulkValues[0][i],-out.bulkValues[1][i]);
        }
        c=next.component;
        m.surfaceValues=out.surfaceValues;
        m.bulkValues=out.bulkValues;
    }
}
void trace() {
    const auto c=square();
    MotionTransport m;
    m.surface="line";
    m.location=Entity::Interface;
    m.bulkValues={{2.}};
    m.surfaceValues={{1.}};
    m.adsorption=.4;
    m.desorption=.8;
    auto equilibrium=moveTransport(c,c,m,.2);
    near(equilibrium.exchange[0],0.);
    near(equilibrium.surfaceAfter[0],std::sqrt(2.));
    near(equilibrium.bulkAfter[0],2.);
    // Uniform initial membrane load, no readsorption. Its decay must
    // enter the two adjacent cells exactly once.
    m.adsorption=0;
    auto drain=moveTransport(c,c,m,.2);
    near(drain.surfaceAfter[0],std::sqrt(2.)/1.16);
    near(drain.bulkAfter[0],2+std::sqrt(2.)*(1-1/1.16));
    near(drain.balance[0],0.);
    m.bulkValues.clear(); m.desorption=0;
    m.surface="bottom"; m.location=Entity::Boundary;
    m.surfaceValues={{1.,0.}};
    m.membrane.diffusion=1.;
    m.membrane.relativeVelocity={0,1}; // normal speed has no tangential part
    auto diffuse=moveTransport(c,c,m,1./12);
    near(diffuse.surfaceValues[0][0],.75);
    near(diffuse.surfaceValues[0][1],.25);
    near(diffuse.surfaceAfter[0],.5);
    near(diffuse.balance[0],0.);
}
void invalid() {
    auto c=square();
    MotionTransport m;
    auto run=[&]{moveTransport(c,c,m,1.);};
    rejects(run);
    m.bulkValues={{1.}};
    rejects([&]{moveTransport(c,c,m,0.);});
    rejects([&]{moveTransport(c,c,m,1.,[]{throw std::runtime_error("cancel");});});
    auto other=c;
    std::swap(other.mesh.cells[0],other.mesh.cells[1]);
    rejects([&]{moveTransport(c,other,m,1.);});
    m.adsorption=1;
    rejects(run);
    m.surfaceValues={{1.},{2.}};
    rejects(run);
    m.surfaceValues={{1.,2.}};
    rejects(run);
    m.surfaceValues={{1.}};
    m.surface="line";
    rejects(run);
    m.surface="";
    m.bulk.diffusion=-1;
    rejects(run);
    m.bulk.diffusion=1;
    m.limits.maxDofs=5;
    rejects(run);
    m.limits=Limits{};
    m.membrane.source=std::numeric_limits<double>::infinity();
    rejects(run);
    m.membrane.source=0;
    m.bulk.relativeVelocity={0,0,1};
    rejects(run);
}
}
int main() {
    try {
        dilution(square()); dilution(tet()); mixing(square()); mixing(tet()); trace(); invalid();
        std::cout<<checks<<" moving transport checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<"After "<<checks<<" checks: "<<e.what()<<"\n";
        return 1;
    }
}
