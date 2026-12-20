#include "penta/flow_transport.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void near(double actual,double reference,double rel=1.e-11) {
    ++checks;
    if (!(std::abs(actual-reference)<=rel*(1+std::abs(reference))))
        throw std::runtime_error("Expected "+std::to_string(reference)+", got "+std::to_string(actual));
}
void rejects(auto fun) {
    ++checks;
    try { fun(); } catch (const std::exception&) { return; }
    throw std::runtime_error("Invalid transport setup accepted.");
}
Component square() {
    Component c;
    c.name="square";
    c.mesh={2,{{0,0},{1,0},{1,1},{0,1}},
            {{{0,1,2},1},{{0,2,3},2}},
            {{{0,1},1},{{2,1},2},{{2,3},3},{{3,0},4}},{{{0,2},10}}};
    return c;
}
Component tet() {
    Component c;
    c.name="tet";
    c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{{0,1,2,3},1}},
            {{{1,2,3},1},{{0,2,3},2},{{0,1,3},3},{{0,1,2},4}},{}};
    return c;
}
Space space(const Component& c,double h=1) {
    return buildSpace(c,buildDomain(c.mesh,Entity::Region,{},h),2);
}
void constant() {
    // Divergence need not vanish pointwise. A P2 perturbation with edge
    // coefficients summing to zero on each triangle has zero cell mean.
    // Combined with no penetration, it satisfies every P1 pressure test.
    const auto c=square();
    const auto s=space(c,2.);
    std::vector<Point> v(s.points.size());
    v[s.edges.at({0,1})]={1,0}; v[s.edges.at({2,3})]={1,0};
    v[s.edges.at({1,2})]={0,1}; v[s.edges.at({0,3})]={0,1};
    v[s.edges.at({0,2})]={-1,-1};
    for (auto& p:v) p[0]+=3;
    for (bool stabilize:{true,false}) {
        FlowTransport f;
        f.capacity=4;
        f.diffusion=.01;
        f.stabilize=stabilize;
        // Independent real, imaginary and signed coordinates.
        for (auto value:{-2.,0.,1.,5.,1.e-8}) {
            f.boundaries={{"inlet",{3},value},{"outlet",{1}}};
            auto result=solveTransport(c,s,v,f);
            for (double x:result.values) near(x,value);
            near(result.inflow,24*std::abs(value));
            near(result.outflow,24*std::abs(value));
            near(result.inventory,8*value);
            near(result.boundaryFlux[0],-24*value);
            near(result.boundaryFlux[1],24*value);
            near(result.balance,0);
        }
    }
}
void transfer() {
    // c=1+2x. Advective flux 2*c and diffusive flux -1. Top and bottom
    // are impermeable. Source 4 balances the change in total flux.
    const auto c=square();
    const auto s=space(c);
    std::vector<Point> v(s.points.size(),{1,0});
    FlowTransport f;
    f.capacity=2; f.diffusion=.5; f.source=4;
    f.boundaries={{"fixed",{3},1},{"robin",{1},0,5./3}};
    const auto sol=solveTransport(c,s,v,f);
    for (Id i=0;i<sol.values.size();++i) near(sol.values[i],1+2*s.points[i][0]);
    near(sol.source,4); near(sol.uptake,5); near(sol.inflow,1); near(sol.outflow,0);
    near(sol.balance,0);
    // An electric field and a prescribed drift cancel advection.
    f.source=0; f.drift={1,0}; f.mobility=2;
    for (auto& p:s.domain.points) f.potential.push_back(p[0]);
    f.boundaries={{"fixed",{3},1},{"flux",{1},1}};
    const auto diffusion=solveTransport(c,s,v,f);
    for (Id i=0;i<diffusion.values.size();++i) near(diffusion.values[i],1+2*s.points[i][0]);
    near(diffusion.boundaryFlux[1],-1); near(diffusion.boundaryFlux[0],1);
    near(diffusion.balance,0);
    // Solve only one side of an interface. The trace matches the
    // selected fluid subdomain even when the global mesh has more cells.
    const auto sub=buildSpace(c,buildDomain(c.mesh,Entity::Region,std::array<Id,1>{0}),2);
    f=FlowTransport{};
    f.boundaries={{"fixed",{0},3},{"robin",{0},3,1,{},true}};
    const auto patch=solveTransport(c,sub,std::vector<Point>(sub.points.size()),f);
    for (auto x:patch.values) near(x,3);
    near(patch.balance,0);
}
void transient3d() {
    auto c=tet();
    const auto s=space(c);
    std::vector<Point> v(s.points.size(),{1,0,0});
    FlowTransport f;
    f.boundaries={{"inlet",{1},2},{"outlet",{0}}};
    const auto transported=solveTransport(c,s,v,f);
    near(transported.inflow,1); near(transported.outflow,1);
    for (auto x:transported.values) near(x,2);
    v.assign(s.points.size(),Point{});
    f.boundaries.clear();
    f.capacity=2; f.source=6; f.decay=2;
    // Uniform relaxation to 3. BE dt=1, then BDF2 dt=1.
    const std::vector<double> initial(4,1.);
    const auto first=solveTransport(c,s,v,f,{1,-1,0,initial,{}});
    const auto second=solveTransport(c,s,v,f,{1.5,-2,.5,first.values,initial});
    for (auto x:first.values) near(x,2);
    for (auto x:second.values) near(x,2.6);
    near(first.balance,0); near(first.inventory,2./3);
    near(second.balance,0); near(second.inventory,2.6/3);
    near(second.storage,.4/3); near(second.decay,2.6/3);
    // Curved tetrahedral faces and volume scale consistently.
    c.mesh.midpoints[{0,1}]={.5,.04,0};
    const auto curved=space(c);
    f=FlowTransport{};
    f.boundaries={{"inlet",{0,1,2,3},42}};
    const auto solution=solveTransport(c,curved,std::vector<Point>(curved.points.size(),{1,1,-.5}),f);
    for (auto x:solution.values) near(x,42);
    near(solution.balance,0);
}
void tangent(const Component& c) {
    const auto s=space(c);
    const int d=s.domain.dimension;
    const Id n=s.domain.points.size(),width=n+d*s.points.size();
    FlowTransport f;
    f.capacity=1.3; f.diffusion=.083; f.source=.2; f.decay=.5;
    f.drift={.15,.25}; f.mobility=.1;
    f.boundaries={{"inlet",{3},1.5},{"outlet",{1}},{"robin",{2},.5,1}};
    if (d==3) f.boundaries.push_back({"fixed",{0},0,0,[](const Point& x) {return 3+x[0];}});
    std::vector<Point> v;
    for (const auto& p:s.points) v.push_back({2+p[0],1+p[1],d==3?.6+p[2]:0});
    std::vector<double> x(n),previous(n),older(n);
    for (Id i=0;i<n;++i) {
        x[i]=.25+i*.3; previous[i]=.1*i; older[i]=-.2*i;
        f.potential.push_back(.25*i);
    }
    const TransportTime time{3,-4,1,previous,older};
    std::vector<double> tangent(n*width);
    auto state=linearizeTransport(c,s,v,f,x,time,
        [&](Id i,Id j,double a){tangent.at(i*width+j)+=a;},
        [&](Id i,Id j,double a){tangent.at(i*width+n+j)+=a;});
    near(state.values.front(),x.front());
    // Every P1 and P2 coordinate, including constrained and velocity
    // rows on inlet/outlet surfaces. Centered differences as an oracle.
    for (Id j=0;j<width;++j) {
        double& value=j<n?x[j]:v[(j-n)/d][(j-n)%d];
        const auto saved=value;
        constexpr double h=1e-5;
        value=saved+h;
        auto plus=linearizeTransport(c,s,v,f,x,time,{},{});
        value=saved-h;
        auto minus=linearizeTransport(c,s,v,f,x,time,{},{});
        value=saved;
        for (Id i=0;i<n;++i) near(tangent[i*width+j],(plus.residual[i]-minus.residual[i])/(2*h),2e-9);
    }
}

void disconnected() {
    // Prescribing a datum on one hydraulic component cannot determine
    // the conserved amount on an entirely separate component.
    auto c=square();
    auto& m=c.mesh;
    m.vertices.insert(m.vertices.end(),{{2,0},{3,0},{2,1}});
    m.cells.push_back({{4,5,6},3});
    m.boundary.insert(m.boundary.end(),{{{4,5},5},{{5,6},6},{{6,4},7}});
    const auto s=space(c);
    std::vector<Point> v(s.points.size());
    FlowTransport f;
    f.boundaries={{"fixed",{0},1},{"outlet",{4}}};
    rejects([&]{solveTransport(c,s,v,f);});
    f.boundaries[1]={"robin",{4},2,1};
    const auto both=solveTransport(c,s,v,f);
    for (Id i=0;i<s.domain.points.size();++i)
        near(both.values.at(i),s.domain.points[i][0]<2.?1.:2.);
    near(both.balance,0);
}

void invalid() {
    const auto c=square();
    auto s=space(c);
    std::vector<Point> v(s.points.size());
    FlowTransport f;
    rejects([&]{solveTransport(c,s,v,f);});
    f.boundaries={{"fixed",{1},1},{"fixed",{2},2}};
    rejects([&]{solveTransport(c,s,v,f);});
    f.boundaries={{"fixed",{1},1},{"outlet",{1}}};
    rejects([&]{solveTransport(c,s,v,f);});
    f.boundaries={{"fixed",{0},1,0,{},true}};
    rejects([&]{solveTransport(c,s,v,f);});
    f.boundaries={{"fixed",{0},1}};
    rejects([&]{solveTransport(c,s,v,f,{2,-1,0,{},{}});});
    rejects([&]{solveTransport(c,s,v,f,{},[]{throw std::runtime_error("cancel");});});
    f.mobility=1;
    rejects([&]{solveTransport(c,s,v,f);});
    f.mobility=0;
    f.limits.maxBytes=100;
    rejects([&]{solveTransport(c,s,v,f);});
    f.limits=Limits{};
    v[1][0]=std::numeric_limits<double>::quiet_NaN();
    rejects([&]{solveTransport(c,s,v,f);});
    v[1][0]=0;
    f.diffusion=-1;
    rejects([&]{solveTransport(c,s,v,f);});
}
} // namespace

int main() {
    try {
        constant(); transfer(); transient3d(); tangent(square()); tangent(tet()); disconnected(); invalid();
        std::cout<<checks<<" flow transport checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<"After "<<checks<<" checks: "<<e.what()<<'\n';
        return 1;
    }
}
