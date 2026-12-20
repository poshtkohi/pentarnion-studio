#include "penta/projection.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void expect(bool b,const char* msg) {
    ++checks;
    if (!b) throw std::runtime_error(msg);
}
void near(double a,double b,double tol=5e-12) {
    ++checks;
    if (!(std::abs(a-b)<=tol))
        throw std::runtime_error("Expected "+std::to_string(b)+", got "+std::to_string(a));
}
void rejects(auto fn) {
    try {fn();} catch (const std::exception&) {++checks;return;}
    throw std::runtime_error("Invalid input accepted.");
}

void moments() {
    for (int d=1;d<=3;++d) for (int n=1;n<=12;++n) {
        const auto& rule=quadrature(d,n);
        for (const auto& q:rule) {
            double sum=0;
            for (int j=0;j<=d;++j) sum+=q.bary[j];
            near(sum,1);
            expect(q.weight>0 && *std::min_element(q.bary.begin(),q.bary.begin()+d+1)>0,
                   "Expected a positive interior rule.");
        }
        // Normalised simplex integral of r^i s^j t^k.
        for (int i=0;i<=n;++i) for (int j=0;j<=(d>1?n-i:0);++j)
            for (int k=0;k<=(d>2?n-i-j:0);++k) {
                double value=0;
                for (const auto& q:rule)
                    value+=q.weight*std::pow(q.bary[1],i)*std::pow(q.bary[2],j)*std::pow(q.bary[3],k);
                const auto exact=std::tgamma(i+1)*std::tgamma(j+1)*std::tgamma(k+1)
                        *std::tgamma(d+1)/std::tgamma(d+i+j+k+1);
                near(value/exact,1,1.e-12);
            }
    }
    rejects([] { quadrature(0); });
    rejects([] { quadrature(2,0); });
    rejects([] { lagrange(3,3,{},{}); });
}
Component square() {
    Component c;
    c.name="plate";
    c.mesh={2,{{0,0},{1,0},{1,1},{0,1}},
            {{{0,1,2},1},{{0,2,3},2}},
            {{{0,1},1},{{1,2},2},{{2,3},3},{{3,0},4}},{{{0,2},10}}};
    return c;
}
Component tetrahedron() {
    Component c;
    c.name="tet";
    c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{{0,1,2,3},1}},
            {{{1,2,3},1},{{0,3,2},2},{{0,1,3},3},{{0,2,1},4}},{}};
    return c;
}
auto values(const Space& s,auto fn) {
    std::vector<double> result;
    for (auto p:s.points) result.push_back(fn(p));
    return result;
}
double quadratic(const Point& p) {
    const auto [x,y,z]=p;
    return x*x+2*x*y+3*z*z-2*y;
}
void polynomial() {
    for (const auto& c:{square(),tetrahedron()}) {
        const auto d=c.mesh.dimension;
        const auto domain=buildDomain(c.mesh,Entity::Region);
        const auto s=buildSpace(c,domain,2);
        expect(s.order==2 && s.points.size()==(d==2?9:10),"Quadratic DOF count.");
        near(s.measure,d==2?1:1./6);
        const auto u=values(s,quadratic);
        near(average(s,u),d==2?-1./6:0);
        for (const auto& e:s.elements) for (const auto& q:quadrature(d)) {
            const auto p=evaluateSpace(e,q.bary);
            const auto [x,y,z]=p.point;
            double value=0;
            Point gradient{};
            for (int i=0;i<e.count;++i) {
                value+=u[e.nodes[i]]*p.values[i];
                for (int k=0;k<3;++k) gradient[k]+=u[e.nodes[i]]*p.gradients[i][k];
            }
            near(value,quadratic(p.point));
            near(gradient[0],2*x+2*y);
            near(gradient[1],2*x-2);
            near(gradient[2],6*z);
            near(probe(s,u,p.point),value);
        }
        const auto r=refineMesh(c.mesh);
        auto fine=c;
        fine.mesh=r.mesh;
        const auto f=buildSpace(fine,buildDomain(fine.mesh,Entity::Region),2);
        const auto lifted=transferSpace(r,s,f,u);
        for (Id i=0;i<f.points.size();++i) near(lifted[i],quadratic(f.points[i]));
        near(integrate(s,u),integrate(f,lifted));
        const auto linear=buildSpace(c,domain,1);
        auto plane=[](Point x){return x[0]+4*x[1]-x[2];};
        const auto raised=transferSpace({},linear,s,values(linear,plane));
        for (Id i=0;i<raised.size();++i) near(raised[i],plane(s.points[i]));
        rejects([&]{probe(s,u,{2,3,4});});
        rejects([&]{buildSpace(c,domain,3);});
        rejects([&]{buildSpace(c,domain,2,[]{throw std::runtime_error("cancelled");});});
        rejects([&]{transferSpace({},s,f,u);});
        rejects([&]{transferSpace({},s,linear,u);});
    }
}
void constrained() {
    auto c=square();
    const auto d=buildDomain(c.mesh,Entity::Region);
    const auto s=buildSpace(c,d,std::array{1,2});
    expect(s.points.size()==6 && !s.edges.contains({0,2}),"Expected one constrained interior edge.");
    expect(s.elements.at(0).count==3 && s.elements.at(1).count==5,"Wrong local space sizes.");
    const auto u=values(s,quadratic);
    for (int i=0;i<=10;++i) {
        const double t=.1*i;
        // The unconstrained quadratic would take 3*t*t-2*t on this edge.
        near(probe(s,u,{t,t}),t);
        const auto& e=s.elements.at(1);
        auto p=evaluateSpace(e,{1-t,t});
        double line=0;
        for (int j=0;j<e.count;++j) line+=u[e.nodes[j]]*p.values[j];
        near(line,t);
    }
    const auto upgraded=buildSpace(c,d,2);
    near(integrate(s,u),integrate(upgraded,transferSpace({},s,upgraded,u)));
    rejects([&]{buildSpace(c,d,std::array{1,2,1});});
    const auto r=refineMesh(c.mesh,std::array<Id,1>{0});
    c.mesh=r.mesh;
    std::vector<int> orders;
    for (auto p:r.cellParents) orders.push_back(s.elements[p].order);
    const auto mixed=buildSpace(c,buildDomain(c.mesh,Entity::Region),orders);
    auto refined=transferSpace(r,s,mixed,u);
    near(integrate(mixed,refined),integrate(s,u));
    near(probe(mixed,refined,{.3,.3}),.3);
    const auto partial=buildSpace(c,buildDomain(c.mesh,Entity::Region,std::array<Id,1>{0}),2);
    rejects([&]{transferSpace(r,s,partial,u);});
}

void curved() {
    auto c=square();
    // x(t)=t, y(t)=-t(1-t)/2 on the lower edge. Exact added area 1/12.
    c.mesh.midpoints[{0,1}]={.5,-.125};
    const auto d=buildDomain(c.mesh,Entity::Region);
    auto s=buildSpace(c,d,2);
    near(s.measure,1+1./12);
    const auto linear=buildSpace(c,d,1);
    const auto flat=buildSpace(square(),d,1);
    rejects([&]{transferSpace({},linear,flat,values(linear,quadratic));});
    const auto wall=buildSpace(c,buildDomain(c.mesh,Entity::Boundary,std::array<Id,1>{0}),2);
    const auto mid=evaluateSpace(wall.elements[0],{.5,.5});
    near(mid.point[1],-.125);
    near(mid.normal[1],-1);
    const auto off=evaluateSpace(wall.elements[0],{.2,.8});
    near(std::hypot(off.normal[0],off.normal[1]),1);
    Geometry line;
    line.dim=1;
    line.nodes[1]={3,4,12};
    const auto tilted=mapGeometry(line,{.5,.5});
    near(tilted.normal[0],.8);
    near(tilted.normal[1],-.6);
    near(tilted.measure,13);
    near(probe(wall,values(wall,[](Point x){return x[1];}),off.point),off.point[1]);
    auto u=values(s,[](Point x){return x[0]+2*x[1];});
    const auto total=integrate(s,u);
    for (int level=0;level<3;++level) {
        auto r=refineMesh(c.mesh,std::array<Id,1>{0});
        curveChildren(c.mesh,r);
        c.mesh=r.mesh;
        const auto next=buildSpace(c,buildDomain(c.mesh,Entity::Region),2);
        near(next.measure,1+1./12);
        auto projected=transferSpace(r,s,next,u);
        near(total,integrate(next,projected));
        near(probe(next,projected,{.5,-.125}),.25);
        s=next;
        u=projected;
    }
    auto invalid=square();
    invalid.mesh.midpoints[{0,1}]={.5,1.5};
    rejects([&]{buildSpace(invalid,d,2);});
    auto volume=tetrahedron();
    volume.mesh.midpoints[{0,1}]={.5,0,-.1};
    const auto face=buildSpace(volume,buildDomain(volume.mesh,Entity::Boundary,std::array<Id,1>{3}),2);
    const auto p=evaluateSpace(face.elements[0],{.2,.4,.4});
    near(std::hypot(p.normal[0],p.normal[1],p.normal[2]),1);
    for (int i=0;i<6;++i) {
        double dot=0;
        for (int j=0;j<3;++j) dot+=p.gradients[i][j]*p.normal[j];
        near(dot,0);
    }
    volume.mesh.midpoints[{0,1}]={.5,0,1.5};
    rejects([&]{buildSpace(volume,buildDomain(volume.mesh,Entity::Region),2);});
}
} // namespace
int main() {
    try {
        moments();
        polynomial();
        constrained();
        curved();
        std::cout<<checks<<" checks on basis, quadrature, geometry, spaces and transfer passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<"After "<<checks<<" checks: "<<e.what()<<'\n';
        return 1;
    }
}
