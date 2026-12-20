#include "penta/fsi.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Line=std::vector<double>;
constexpr double pi=std::numbers::pi,H=.41,L=2.5;
bool same(double x,double y) { return std::abs(x-y)<1e-11; }
Line grid(double a,double b,int n,double grading=1) {
    Line x;
    for(int i=0;i<=n;++i) {
        const double r=double(i)/n;
        x.push_back(a+(b-a)*(grading==1?r:std::expm1(r*std::log(grading))/(grading-1)));
    }
    return x;
}
void append(Line& x,const Line& y) { x.insert(x.end(),y.begin()+1,y.end()); }
double radius(Point a) { return std::hypot(a[0]-.2,a[1]-.2); }
struct Patch {
    Mesh m;
    std::map<std::array<long long,2>,Id> ids;
    Patch() { m.dimension=2; }
    Id vertex(Point a) {
        auto [it,fresh]=ids.emplace(std::array{std::llround(a[0]*1e12),std::llround(a[1]*1e12)},m.vertices.size());
        if(fresh) m.vertices.push_back(a);
        return it->second;
    }
    void quad(Point a,Point b,Point c,Point d) {
        // Mirror the diagonals around the obstacle centreline. Otherwise
        // a mesh bias can swamp the small vertical load on the beam.
        if(a[1]+b[1]+c[1]+d[1]<.8) {
            m.cells.push_back({{vertex(a),vertex(b),vertex(d)}});
            m.cells.push_back({{vertex(b),vertex(c),vertex(d)}});
        } else {
            m.cells.push_back({{vertex(a),vertex(b),vertex(c)}});
            m.cells.push_back({{vertex(a),vertex(c),vertex(d)}});
        }
    }
    void rectangle(const Line& x,const Line& y) {
        for(Id j=1;j<y.size();++j) for(Id i=1;i<x.size();++i)
            quad({x[i-1],y[j-1]},{x[i],y[j-1]},{x[i],y[j]},{x[i-1],y[j]});
    }
    void skin(bool solid) {
        std::map<std::array<Id,2>,int> edges;
        for(const auto& e:m.cells) for(int i=0;i<3;++i) {
            Id a=e.nodes[i],b=e.nodes[(i+1)%3];
            ++edges[{std::min(a,b),std::max(a,b)}];
        }
        for(const auto& [key,count]:edges) if(count==1) {
            const auto a=m.vertices[key[0]],b=m.vertices[key[1]];
            Point midpoint={(a[0]+b[0])*.5,(a[1]+b[1])*.5};
            int tag;
            if(same(radius(a),.05) && same(radius(b),.05) &&
               (!solid || (a[0]<.25+1e-11 && b[0]<.25+1e-11 && std::abs(a[1]-b[1])>1e-11))) {
                const auto scale=.05/radius(midpoint);
                for(int k=0;k<2;++k) midpoint[k]=.2+(midpoint[k]-.2)*scale;
                m.midpoints[key]=midpoint;
                tag=solid?1:4;
            } else if(solid) tag=2;
            else if(same(midpoint[0],0)) tag=1;
            else if(same(midpoint[0],L)) tag=2;
            else if(same(midpoint[1],0) || same(midpoint[1],H)) tag=3;
            else if(same(midpoint[0],.6) || same(midpoint[1],.19) || same(midpoint[1],.21)) tag=5;
            else throw std::logic_error("Unexpected internal Turek-Hron patch edge.");
            m.boundary.push_back({{key[0],key[1]},tag});
        }
    }
};
} // namespace

TurekHron turekHron(int variant,int level) {
    if((variant!=1 && variant!=2) || level<0 || level>2)
        throw std::invalid_argument("Use Turek-Hron variant 1 or 2 and level 0 to 2.");
    const int r=1<<level;
    const auto x=grid(.1,.3,6*r),upper=grid(.21,.3,3*r),lower=grid(.1,.19,3*r);
    const auto core=grid(.19,.21,2*r),upperWall=grid(.3,H,3*r),lowerWall=grid(0,.1,3*r);
    const auto beam=grid(.3,.6,10*r),outlet=grid(.6,L,11*r,12);
    const auto rays=grid(0,1,3*r,2);
    Patch wet,dry;
    // A horseshoe band joins the wet cylinder arc to a rectangular patch.
    // Its two open radial rows are the first sections of the beam faces.
    std::vector<std::vector<Point>> rows;
    auto ray=[&](double a,double b,double angle) {
        auto& row=rows.emplace_back();
        const Point center{.2+.05*std::cos(angle),.2+.05*std::sin(angle)};
        for(auto t:rays) row.push_back({center[0]*(1-t)+a*t,center[1]*(1-t)+b*t});
    };
    const double theta=std::asin(.2);
    for(auto y:upper) ray(.3,y,theta+(pi/4-theta)*(y-.21)/.09);
    for(int i=6*r-1;i>=0;--i) ray(x[i],.3,std::atan2(.1,x[i]-.2));
    for(int i=6*r-1;i>=0;--i) ray(.1,x[i],std::atan2(x[i]-.2,-.1));
    for(int i=1;i<=6*r;++i) ray(x[i],.1,std::atan2(-.1,x[i]-.2));
    for(int i=1;i<=3*r;++i) ray(.3,lower[i],-theta-(pi/4-theta)*(.19-lower[i])/.09);
    for(Id j=1;j<rows.size();++j) for(Id i=1;i<rays.size();++i)
        wet.quad(rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]);
    wet.rectangle(grid(0,.1,3*r),x);
    wet.rectangle(beam,lower);
    wet.rectangle(beam,upper);
    Line y=lower; append(y,core); append(y,upper);
    wet.rectangle(outlet,y);
    Line all=grid(0,.1,3*r); append(all,x); append(all,beam); append(all,outlet);
    wet.rectangle(all,lowerWall);
    wet.rectangle(all,upperWall);
    // Clamp the beam to the circular arc. The tip centre is an actual vertex.
    auto root=[](double y){ return .2+std::sqrt(.05*.05-(y-.2)*(y-.2)); };
    auto point=[&](Id i,double y)->Point {return {(1-rays[i])*root(y)+rays[i]*.3,y};};
    for(Id j=1;j<core.size();++j) for(Id i=1;i<rays.size();++i)
        dry.quad(point(i-1,core[j-1]),point(i,core[j-1]),point(i,core[j]),point(i-1,core[j]));
    dry.rectangle(beam,core);
    wet.skin(false);
    dry.skin(true);
    TurekHron h;
    h.fluid.name="fluid"; h.solid.name="solid";
    h.fluid.mesh=std::move(wet.m); h.solid.mesh=std::move(dry.m);
    h.fluid.selections={{"inlet",Entity::Boundary,{1},{}},{"outlet",Entity::Boundary,{2},{}},
        {"wall",Entity::Boundary,{3},{}},{"cylinder",Entity::Boundary,{4},{}},{"beam",Entity::Boundary,{5},{}}};
    h.solid.selections={{"root",Entity::Boundary,{1},{}},{"interface",Entity::Boundary,{2},{}}};
    auto& p=h.plan;
    p.fluidBoundary="beam"; p.solidBoundary="interface";
    p.fluid.regions={{"",1000,1}};
    p.fluid.boundaries={{"inlet","velocity",{},[variant](Point x,double t)->Point {
        const double mean=variant==1?.2:(t<2?.5*(1-std::cos(pi*t/2)):1.);
        return {6*mean*x[1]*(H-x[1])/(H*H),0,0};
    }},{"outlet","pressure"}};
    p.solid.mode="plane_strain";
    p.solid.regions={{"",{"saint_venant_kirchhoff",{},1.4e6,.4},variant==1?1000.:10000.}};
    p.solid.boundaries={{"root","fixed"}};
    p.relaxation=variant==1?.5:.15;
    if(variant==2) {
        p.times={0,.002,.004,.006};
        p.absoluteTolerance=1.e-13;
    }
    return h;
}
} // namespace penta::mp
