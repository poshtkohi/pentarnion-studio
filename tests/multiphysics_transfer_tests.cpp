#include "penta/transfer.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;

void expect(bool ok,const char* reason) {
    ++checks;
    if (!ok) throw std::runtime_error(reason);
}
void reject(auto fn) {
    try { fn(); }
    catch (const std::invalid_argument&) { ++checks; return; }
    throw std::runtime_error("Expected incompatible transfer rejection.");
}

Mesh planar() {
    return {2,{{0,0},{2,0},{2,1},{0,1}},{{{0,1,2},1},{{0,2,3},2}},
            {{{1,0},1},{{1,2},2},{{3,2},3},{{0,3},4}},{{{2,0},5}}};
}
Mesh volume() {
    return {3,{{0,0,0},{2,0,0},{0,1,0},{0,0,1},{0,0,-2}},
            {{{0,1,2,3},1},{{1,0,2,4},2}},
            {{{0,1,3},1},{{1,2,3},1},{{0,2,3},1},{{0,1,4},2},{{1,2,4},2},{{0,2,4},2}},
            {{{2,1,0},3}}};
}

// Integrate every source simplex using its own volume or surface
// quadrature, with a piecewise constant capacity for the second test.
long double integral(const Domain& d,const std::vector<double>& y,bool weighted) {
    long double sum=0;
    for (const auto& e:d.elements) {
        const double capacity=weighted?1.0+e.cell.tag:1.0;
        for (int j=0;j<d.corners;++j)
            sum+=static_cast<long double>(e.measure)*capacity*y[e.cell.nodes[j]]/d.corners;
    }
    return sum;
}

void checkTransfer(const Refinement& r,const Domain& a,const Domain& b) {
    // Four coordinates are independent. Each may have a different sign.
    for (int k=0;k<4;++k) {
        auto field=[&](const Point& p) {
            return (k%2?-1:1)*(0.25+k+(k+1)*p[0]+0.75*p[1]-p[2]);
        };
        std::vector<double> y;
        for (const auto& p:a.points) y.push_back(field(p));
        auto z=transferP1(r,a,b,y);
        expect(z.size()==b.points.size(),"Incorrect number of nodal values.");
        for (Id i=0;i<z.size();++i)
            expect(std::abs(z[i]-field(b.points[i]))<1e-12,"An affine field changed on refinement.");
    }
    std::vector<double> y;
    for (Id i=0;i<a.points.size();++i) y.push_back(std::cos(0.7*double(i))+0.2);
    const auto z=transferP1(r,a,b,y);
    const auto [lo,hi]=std::minmax_element(y.begin(),y.end());
    for (double v:z) expect(*lo<=v && v<=*hi,"Transfer created a new extremum.");
    for (bool weighted:{false,true}) {
        const auto before=integral(a,y,weighted), after=integral(b,z,weighted);
        expect(std::abs(after-before)<1e-12L*std::max(std::abs(before),static_cast<long double>(a.measure)),
               "P1 transfer changed the stored amount.");
    }
}

void domains(Mesh m) {
    const double thickness=m.dimension==2?0.025:1;
    for (int level=0;level<3;++level) {
        const auto marked=level==1?std::vector<Id>{}:std::vector<Id>{0};
        auto r=refineMesh(m,marked);
        for (auto kind:{Entity::Region,Entity::Boundary,Entity::Interface}) {
            const auto a=buildDomain(m,kind,{},thickness);
            const auto b=buildDomain(r.mesh,kind,{},thickness);
            checkTransfer(r,a,b);

            // Reverse the local order so no global-to-local ID agreement
            // is assumed, including for a mesh made of one selected face.
            std::vector<Id> ord(b.elements.size());
            std::iota(ord.rbegin(),ord.rend(),Id(0));
            checkTransfer(r,a,buildDomain(r.mesh,kind,ord,thickness));
        }

        // A trace may jump across a material boundary. Preserve the two
        // states independently even at geometrically coincident nodes.
        const auto joint=buildDomain(r.mesh,Entity::Interface,{},thickness);
        for (int tag:{1,2}) {
            const Selection s{"part",Entity::Region,{tag},{}};
            const auto x=buildDomain(m,s.entity,select(m,s),thickness);
            const auto y=buildDomain(r.mesh,s.entity,select(r.mesh,s),thickness);
            checkTransfer(r,x,y);
            const double value=tag==1?310:285;
            const auto fine=transferP1(r,x,y,std::vector<double>(x.points.size(),value));
            for (Id v:joint.vertices)
                expect(fine.at(y.local[v])==value,"The two interface traces were mixed.");
        }
        m=std::move(r.mesh);
    }
}

void scaledGeometry() {
    auto m=volume();
    for (auto& p:m.vertices) for (auto& c:p) c+=0.123;
    auto r=refineMesh(m);
    auto fine=r.mesh;
    for (Mesh* mesh:{&m,&fine}) for (auto& p:mesh->vertices) for (auto& c:p) c*=1e-6;
    checkTransfer(r,buildDomain(m,Entity::Region),buildDomain(fine,Entity::Region));
    checkTransfer(r,buildDomain(m,Entity::Interface),buildDomain(fine,Entity::Interface));
}

void limits() {
    const auto m=planar();
    auto r=refineMesh(m);
    const auto a=buildDomain(m,Entity::Region);
    const auto b=buildDomain(r.mesh,Entity::Region);
    const std::vector<double> values(a.points.size(),1);
    reject([&]{transferP1(r,a,b,{});});
    reject([&]{auto y=values; y[0]=std::numeric_limits<double>::infinity(); transferP1(r,a,b,y);});
    reject([&]{transferP1(r,a,buildDomain(r.mesh,Entity::Boundary),values);});
    reject([&]{transferP1(r,a,buildDomain(r.mesh,Entity::Region,std::array<Id,1>{0}),values);});
    reject([&]{auto d=b; d.points.back()[0]+=0.1; transferP1(r,a,d,values);});
    reject([&]{auto d=b; d.elements[0].measure*=0.7; transferP1(r,a,d,values);});
    reject([&]{auto d=b; d.vertices[0]=noDomainIndex; transferP1(r,a,d,values);});
    reject([&]{auto s=r; s.cellParents[0]=1; transferP1(s,a,b,values);});
    reject([&]{auto s=r; s.parents.back()={0,999}; transferP1(s,a,b,values);});
    reject([&]{auto s=r; s.parents.pop_back(); transferP1(s,a,b,values);});
    int polls=0;
    bool stopped=false;
    try {
        transferP1(r,a,b,values,[&]{ if (++polls==5) throw std::runtime_error("Stop transfer."); });
    } catch (const std::runtime_error&) {stopped=true;}
    expect(stopped,"Missing cancellation point.");
}
} // namespace

int main() {
    try {
        domains(planar());
        domains(volume());
        scaledGeometry();
        limits();
        std::cout<<"Conservative P1 transfer passed ("<<checks<<" invariants).\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
