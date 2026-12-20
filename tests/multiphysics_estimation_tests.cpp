#include "penta/estimation.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;

void test(bool ok,const char* why) {
    ++checks;
    if (!ok) throw std::runtime_error(why);
}
void near(double value,double expected) {
    ++checks;
    if (!(std::abs(value-expected)<=2e-13*(1+std::abs(expected))))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(value));
}
void rejects(auto run) {
    try { run(); }
    catch (const std::invalid_argument&) { ++checks; return; }
    throw std::runtime_error("Invalid estimator input was accepted.");
}

Mesh square() {
    return {2,{{0,0},{1,0},{0,1},{1,1}},{{{0,1,2},1},{{3,2,1},1}},
            {{{0,1},1},{{1,3},2},{{3,2},3},{{2,0},4}},{{{2,1},8}}};
}

Solution field(const Domain& d,auto evaluate) {
    Solution u;
    u.points=d.points;
    for (const auto& p:u.points) u.values.push_back(evaluate(p));
    for (const auto& e:d.elements) {
        u.cells.push_back(e.cell);
        u.cellSource.push_back(0);
        Point flux{};
        for (int i=0;i<d.corners;++i) for (int k=0;k<3;++k)
            flux[k]-=u.values[e.cell.nodes[i]]*e.gradients[i][k];
        u.flux.push_back(flux);
    }
    return u;
}
auto linear=[](const Point& p){return 1+2*p[0]-3*p[1]+4*p[2];};
auto ramp=[](const Point& p){return std::max(0.,p[0]+p[1]-1);};

void planar() {
    const Domain d=buildDomain(square(),Entity::Region);
    const auto affine=estimateSpatial(d,field(d,linear));
    for (Id i=0;i<2;++i) {
        near(affine.residual.at(i),0);
        near(affine.jump.at(i),0);
        near(affine.recovery.at(i),0);
    }
    // The gradients differ by (1,1) on a common edge of length sqrt(2).
    // Both shared nodes recover (1/2,1/2). Integrate the discrepancy exactly.
    auto u=field(d,ramp);
    u.cellSource={3,-4};
    const auto estimate=estimateSpatial(d,u);
    for (Id i=0;i<2;++i) {
        near(estimate.residual.at(i),3+i);
        near(estimate.jump.at(i),std::sqrt(2.));
        near(estimate.recovery.at(i),std::sqrt(1./8));
    }
    u.flux[1]={1,-1,0};
    near(estimateSpatial(d,u).jump[0],0); // tangential difference only

    // Retain an interface kink without averaging across tagged materials.
    auto m=square();
    m.cells[1].tag=2;
    auto tagged=buildDomain(m,Entity::Region);
    auto across=estimateSpatial(tagged,field(tagged,ramp));
    near(across.recovery[0],0);
    near(across.recovery[1],0);
    near(across.jump[0],std::sqrt(2.));
    auto restricted=buildDomain(m,Entity::Region,std::array<Id,1>{1});
    auto only=estimateSpatial(restricted,field(restricted,ramp));
    test(only.jump.size()==1,"Unexpected result length on selected domain.");
    near(only.jump[0],0);

    // Areas 1/2 and 1 on a sheet of thickness 1/4. Swap row order.
    m.cells[1].tag=1;
    m.vertices[3]={2,1,0};
    auto irregular=buildDomain(m,Entity::Region,std::array<Id,2>{1,0},.25);
    auto r=estimateSpatial(irregular,field(irregular,ramp));
    near(r.recovery[0],.5/3);
    near(r.recovery[1],std::sqrt(.5)/3);
    near(r.jump[1],std::sqrt(.5));
}

void volume() {
    Mesh mesh{3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{0,0,-1}},
        {{{0,1,2,3},1},{{2,0,4,1},1}},{},{{{2,1,0},4}}};
    for (const double scale:{1.,1e-6}) {
        for (auto& p:mesh.vertices) for (auto& x:p) x*=scale;
        auto d=buildDomain(mesh,Entity::Region);
        auto u=field(d,[](const Point& p){return std::abs(p[2]);});
        u.cellSource={2,2};
        auto r=estimateSpatial(d,u);
        for (Id i=0;i<2;++i) {
            near(r.jump[i]/std::pow(scale,1.5),std::sqrt(std::sqrt(2.)));
            near(r.recovery[i]/std::pow(scale,1.5),std::sqrt(.1));
            near(r.residual[i]/std::pow(scale,2.5),2/std::sqrt(3.));
        }
        const auto shared=buildDomain(mesh,Entity::Interface);
        const auto one=estimateSpatial(shared,field(shared,linear));
        near(one.jump[0],0);
        near(one.recovery[0],0);
    }
}

void surfaces() {
    // Two non-coplanar facets. Each contributes one unit of outward flux.
    Mesh wedge{3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{{0,1,2,3},1}},
               {{{0,1,2},2},{{3,0,2},2}},{}};
    const auto d=buildDomain(wedge,Entity::Boundary);
    auto folded=field(d,[](const Point& p){return p[0]+p[2];});
    auto f=estimateSpatial(d,folded);
    near(f.jump[0],std::sqrt(2.));
    near(f.jump[1],std::sqrt(2.));
    folded.flux[1]={0,0,1};
    near(estimateSpatial(d,folded).jump[1],0);

    // A one-dimensional interior trace. Both endpoints use planar thickness.
    Mesh strip{2,{{0,0},{1,0},{3,0},{1,1},{1,-1}},
        {{{0,1,3},1},{{1,2,3},1},{{1,0,4},2},{{2,1,4},2}},
        {},{{{1,0},8},{{1,2},8}}};
    const auto joint=buildDomain(strip,Entity::Interface,{},.25);
    const auto s=estimateSpatial(joint,field(joint,[](const Point& p){return std::max(0.,3*p[0]-3);}));
    near(s.jump[0],3*std::sqrt(1.5*.25/2));
    near(s.jump[1],s.jump[0]);
    near(s.recovery[0],1/std::sqrt(3.));
    near(s.recovery[1],1/std::sqrt(6.));
}

void invalidData() {
    const auto d=buildDomain(square(),Entity::Region);
    const auto u=field(d,linear);
    const auto bad=[&](auto mutate) {
        auto copy=d;
        auto v=u;
        mutate(copy,v);
        rejects([&]{estimateSpatial(copy,v);});
    };
    bad([](auto& dom,auto&){dom.corners=5;});
    bad([](auto& dom,auto&){dom.elements[0].measure=0;});
    bad([](auto& dom,auto&){dom.elements[0].gradients[2]={};});
    bad([](auto& dom,auto& v){dom.elements[1].cell.nodes[0]=v.cells[1].nodes[0]=1234;});
    bad([](auto&,auto& v){v.cells[1].tag=9;});
    bad([](auto&,auto& v){v.values.pop_back();});
    bad([](auto&,auto& v){v.points[0][0]=2;});
    bad([](auto&,auto& v){v.flux.clear();});
    bad([](auto&,auto& v){v.cellSource.pop_back();});
    bad([](auto&,auto& v){v.flux[0][1]=std::numeric_limits<double>::infinity();});
    bad([](auto&,auto& v){v.cellSource[0]=std::numeric_limits<double>::quiet_NaN();});
    bad([](auto&,auto& v){v.values[0]=std::numeric_limits<double>::infinity();});
    int calls=0;
    struct Stop {};
    try {
        estimateSpatial(d,u,[&]{if (++calls==4) throw Stop{};});
    } catch (const Stop&) {test(calls==4,"Cancellation delay."); return;}
    throw std::runtime_error("Estimator ignored cancellation.");
}
} // namespace

int main() {
    try {
        planar();
        volume();
        surfaces();
        invalidData();
        std::cout<<checks<<" spatial estimation checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
