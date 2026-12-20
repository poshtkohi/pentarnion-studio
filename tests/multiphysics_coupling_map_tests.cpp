#include "penta/coupling_map.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
using Vec=std::vector<double>;
void near(double actual,double expected,double eps=2.e-11) {
    if(!(std::abs(actual-expected)<=eps*std::max(1.,std::abs(expected)))) {
        std::cerr<<actual<<" != "<<expected<<"\n";
        throw std::runtime_error("Conservative projection mismatch.");
    }
}
void rejects(auto f) {
    try {f();} catch(const std::invalid_argument&) {return;}
    throw std::runtime_error("Invalid transfer accepted.");
}
double dot(const Vec& x,const Vec& y) {
    return std::inner_product(x.begin(),x.end(),y.begin(),0.);
}
Mesh square(Point centre,double split) {
    return {2,{{0,0},{1,0},{1,1},{0,1},centre,{split,0}},
        {{{0,5,4}},{{5,1,4}},{{1,2,4}},{{2,3,4}},{{3,0,4}}},
        {{{0,5}},{{5,1}},{{1,2}},{{2,3}},{{3,0}}},{}};
}
Mesh tet(Point centre) {
    return {3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},centre},
        {{{0,1,2,4}},{{1,2,3,4}},{{0,1,3,4}},{{0,2,3,4}}},
        {{{1,2,3}},{{0,2,3}},{{0,1,3}},{{0,1,2}}},{}};
}
Mesh faceSplit(Point p) {
    return {3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},p},
        {{{0,1,4,3}},{{0,2,4,3}},{{1,2,4,3}}},
        {{{0,1,4}},{{0,4,2}},{{2,4,1}},{{1,2,3}},{{0,2,3}},{{0,1,3}}},{}};
}

// Check projection moments against the analytic consistent P1 mass
// matrix times a global affine field, independently of the source mesh.
void checkProjection(const Domain& a,const Domain& b) {
    auto p=couplingMap(a,b);
    Vec data(a.points.size(),1.);
    for(double x:p.apply(data)) near(x,1);
    for(double w:p.weights) if(!(w>=0 && w<=1+1.e-12)) throw std::runtime_error("Bad weight.");
    auto exact=[](Point x){return 1+2*x[0]-3*x[1]+4*x[2];};
    std::transform(a.points.begin(),a.points.end(),data.begin(),exact);
    Vec moment(b.points.size(),0.);
    int n=b.corners;
    for(const auto& e:b.elements) {
        const auto& nodes=e.cell.nodes;
        for(int i=0;i<n;++i) for(int j=0;j<n;++j)
            moment[nodes[i]]+=e.measure*(1+(i==j))*exact(b.points[nodes[j]])/(n*(n+1));
    }
    auto dst=p.apply(data);
    for(Id i=0;i<dst.size();++i) near(dst[i],moment[i]/b.weights[i]);
    // A nonlinear nodal field is only piecewise affine, so compare
    // each target moment against the reversed overlap map.
    for(Id j=0;j<data.size();++j) data[j]=std::sin(.37+j);
    dst=p.apply(data);
    near(p.defect(data,dst)/b.measure,0);
    auto reverse=couplingMap(b,a);
    for(Id j=0;j<data.size();++j) data[j]*=a.weights[j];
    Vec load=reverse.transpose(data);
    for(Id i=0;i<dst.size();++i) near(load[i]/b.weights[i],dst[i]);
    Vec force(dst.size());
    std::iota(force.begin(),force.end(),1.);
    auto transferred=p.transpose(force);
    for(Id j=0;j<data.size();++j) data[j]/=a.weights[j];
    near(dot(force,dst),dot(transferred,data));
    near(std::accumulate(transferred.begin(),transferred.end(),0.),std::accumulate(force.begin(),force.end(),0.));
}
void all() {
    const auto a=square({.3,.6},.27),b=square({.74,.3},.83);
    const auto s=buildDomain(a,Entity::Region,{},.02),t=buildDomain(b,Entity::Region,{},.02);
    checkProjection(s,t);
    checkProjection(buildDomain(a,Entity::Boundary),buildDomain(b,Entity::Boundary));
    auto q=tet({.1,.17,.2}),r=tet({.65,.1,.13});
    checkProjection(buildDomain(q,Entity::Region),buildDomain(r,Entity::Region));
    for(int i=1;i<=9;++i) {
        auto u=tet({i*.025,.13,.18});
        auto v=tet({.25,.33,i*.04});
        checkProjection(buildDomain(u,Entity::Region),buildDomain(v,Entity::Region));
    }
    // Nanoscale supports must not rely on an absolute metre tolerance.
    for(auto* mesh:{&q,&r}) for(auto& x:mesh->vertices) for(auto& v:x) v*=1.e-8;
    checkProjection(buildDomain(q,Entity::Region),buildDomain(r,Entity::Region));
    const auto c=faceSplit({.25,.4,0}),d=faceSplit({.33,.18,0});
    checkProjection(buildDomain(c,Entity::Boundary),buildDomain(d,Entity::Boundary));
    checkProjection(buildDomain(c,Entity::Region),buildDomain(d,Entity::Region));
    Vec x(s.points.size());
    std::iota(x.begin(),x.end(),1.);
    if(couplingMap(s,s).apply(x)!=x) throw std::runtime_error("Identity changed nodal values.");
    const std::array<Id,5> shuffled{4,1,3,2,0};
    const auto same=buildDomain(a,Entity::Region,shuffled,.02);
    auto mapped=couplingMap(s,same).apply(x);
    for(Id i=0;i<mapped.size();++i) near(mapped[i],x[s.local[same.vertices[i]]]);
    auto shifted=a;
    for(auto& p:shifted.vertices) p[0]+=.005;
    rejects([&]{couplingMap(s,buildDomain(shifted,Entity::Region,{},.02));});
    rejects([&]{couplingMap(s,buildDomain(b,Entity::Boundary));});
    rejects([&]{couplingMap(s,buildDomain(b,Entity::Region));});
    rejects([&]{couplingMap(s,t).apply({});});
    rejects([&]{couplingMap(s,t).transpose({});});
    rejects([&]{couplingMap(s,t).defect(x,{});});
    bool cancelled=false;
    try {couplingMap(s,t,[&]{throw 7;});} catch(int code) {cancelled=code==7;}
    if(!cancelled) throw std::runtime_error("Transfer ignored cancellation.");
}
} // namespace

int main() {
    try {
        all();
        std::cout<<"Conservative coupling checks passed.\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n'; return 1;
    }
}
