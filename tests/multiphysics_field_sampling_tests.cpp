#include <penta/deformation.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace penta::mp;

namespace {
void require(bool ok) {if(!ok) throw std::runtime_error("Field sampling check failed.");}
double areaXY(const FieldView& a) {
    double area=0;
    for(auto t:a.triangles) {
        const auto p=a.points[t[0]],q=a.points[t[1]],r=a.points[t[2]];
        area+=.5*std::abs((q[0]-p[0])*(r[1]-p[1])-(q[1]-p[1])*(r[0]-p[0]));
    }
    return area;
}
}
int main() {
    Component c;
    c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{{0,1,2,3}}},{{{0,1,2}}},{},{}};
    for(int order:{1,2}) {
        auto s=buildSpace(c,buildDomain(c.mesh,Entity::Region),order);
        std::vector<double> a;
        std::vector<Point> u;
        for(auto p:s.points) {a.push_back(p[0]+p[1]+2*p[2]); u.push_back({p[0],0,0});}
        ViewOptions v;
        v.position=.25; v.section=Section::Cut;
        auto cut=sampleField(s,a,v);
        require(std::abs(areaXY(cut)-.28125)<1e-12);
        for(std::size_t i=0;i<cut.points.size();++i) {
            auto p=cut.points[i];
            require(std::abs(p[2]-.25)<1e-12 && std::abs(cut.scalars[i]-p[0]-p[1]-.5)<1e-12);
        }
        v.scale=2; v.original=true;
        auto moved=sampleField(s,a,v,u,u);
        require(!moved.lines.empty() && std::abs(areaXY(moved)-.84375)<1e-12);
        v.section=Section::Below;
        auto clipped=sampleField(s,a,v,u);
        for(auto p:clipped.points) require(p[2]<=.25);
        v.section=Section::Above;
        for(auto p:sampleField(s,a,v,u).points) require(p[2]>=.25);
        v.section=Section::Full; v.cellValues=true;
        for(auto z:sampleField(s,std::array{7.},v,u).scalars) require(z==7.);
        auto side=buildDomain(c.mesh,Entity::Boundary);
        const auto f=supportForce(s,side,std::vector<Point>(s.points.size(),Point{1,2,3}));
        require(f[0]==(order==1?3:6) && f[1]==2*f[0]);
        ExpansionField exp{s,a,{.2},.125};
        require(std::abs(exp.extension(0,{.5,.25,.125,.125})-.1)<1e-12);
        bool rejected=false;
        try {v.section=Section::Cut; v.position=2; sampleField(s,std::array{7.},v,u);}
        catch(const std::invalid_argument&){rejected=true;}
        require(rejected);
    }
    // A section coinciding with a complete internal facet must appear once.
    c.mesh.boundary.clear(); // common face becomes internal
    c.mesh.vertices.push_back({0,0,-1});
    c.mesh.cells.push_back({{0,1,2,4}});
    for(int order:{1,2}) {
        auto s=buildSpace(c,buildDomain(c.mesh,Entity::Region),order);
        ViewOptions v;
        v.section=Section::Cut;
        v.cellValues=true;
        constexpr std::array a{1.,2.};
        require(std::abs(areaXY(sampleField(s,a,v))-.5)<1e-12);
        v.section=Section::Below;
        auto bottom=sampleField(s,a,v);
        require(std::abs(areaXY(bottom)-1)<1e-12);
        for(double z:bottom.scalars) require(z==2);
        v.section=Section::Above;
        auto top=sampleField(s,a,v);
        require(std::abs(areaXY(top)-1)<1e-12);
        for(double z:top.scalars) require(z==1);
        v.maxPoints=2;
        bool bounded=false;
        try {sampleField(s,a,v);} catch(const std::length_error&) {bounded=true;}
        require(bounded);
    }
    // Changing local order across a shared edge must leave only the exterior.
    Component plate;
    plate.mesh={2,{{.1,.2},{.93,.2},{.93,.98},{.1,.98}},
                {{{0,1,2}},{{2,3,0}}},{},{},{}};
    for(int order:{1,2}) {
        auto s=buildSpace(plate,buildDomain(plate.mesh,Entity::Region),order);
        ViewOptions v;
        v.cellValues=true; v.original=true; v.scale=10;
        auto view=sampleField(s,std::array{0.,1.},v,std::vector<Point>(s.points.size(),{0,.1,0}));
        require(view.lines.size()==std::size_t(4*order));
        require(view.triangles.size()==std::size_t(2*order*order));
    }
    Tensor stress{3,0,0,0,0,0,0,0,0};
    auto fields=deriveFields(std::span(&stress,1),std::span(&stress,1));
    require(std::abs(fields.mises.front()-3)<1e-12 && fields.hydrostatic.front()==-1);
    std::cout<<"Checked sections, clipping, expansion, vector overlays, tensor diagnostics and support totals.\n";
}
