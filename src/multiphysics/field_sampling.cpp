#include "penta/deformation.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace penta::mp {
namespace {
using Face=std::array<std::size_t,3>;
struct Sample {
    Point ref{},x{},arrow{};
    double value{};
};
Sample blend(const Sample& a,const Sample& b,double t) {
    Sample m;
    for(int k=0;k<3;++k) {
        m.x[k]=std::lerp(a.x[k],b.x[k],t);
        m.ref[k]=std::lerp(a.ref[k],b.ref[k],t);
        m.arrow[k]=std::lerp(a.arrow[k],b.arrow[k],t);
    }
    m.value=std::lerp(a.value,b.value,t);
    return m;
}
double norm(Point p) {return std::hypot(p[0],p[1],p[2]);}
Point minus(Point p,const Point& q) {for(int j=0;j<3;++j)p[j]-=q[j];return p;}
Point cross(const Point& p,const Point& q) {
    return {p[1]*q[2]-p[2]*q[1],p[2]*q[0]-p[0]*q[2],p[0]*q[1]-p[1]*q[0]};
}
using Polygon=std::vector<Sample>;
void uniquePush(Polygon& poly,const Sample& p) {
    for(const auto& a:poly) if(a.ref==p.ref) return;
    poly.push_back(p);
}
void drawArrows(FieldView& out,const std::vector<Sample>& centers,std::size_t count,int dim) {
    if(!count || centers.empty()) return;
    Point lo=out.points.front(),hi=lo;
    for(const auto& p:out.points) for(int j=0;j<dim;++j) {
        lo[j]=std::min(lo[j],p[j]); hi[j]=std::max(hi[j],p[j]);
    }
    double maximum=0;
    for(const auto& s:centers) maximum=std::max(maximum,norm(s.arrow));
    if(!maximum) return;
    const double length=.06*norm(minus(hi,lo));
    const auto stride=1+(centers.size()-1)/count;
    for(std::size_t i=0;i<centers.size();i+=stride) {
        const auto& s=centers[i];
        const auto m=norm(s.arrow);
        if(m<1e-8*maximum) continue;
        auto end=s.x;
        for(int j=0;j<dim;++j) end[j]+=length*(s.arrow[j]/maximum);
        Point side=cross(s.arrow,std::abs(s.arrow[2])<.9*m?Point{0,0,1}:Point{1,0,0});
        out.lines.push_back({s.x,end});
        for(double sign:{-1.,1.}) {
            auto barb=end;
            for(int j=0;j<dim;++j) barb[j]+=length/maximum*(sign*.10*side[j]-.25*s.arrow[j]);
            out.lines.push_back({end,barb});
        }
    }
}
} // namespace

FieldView sampleField(const Space& space,std::span<const double> values,const ViewOptions& opt,
                      std::span<const Point> displacement,std::span<const Point> arrows,const Check& check) {
    const auto dim=space.domain.dimension;
    const auto ne=space.elements.size(),n=space.points.size();
    if(!ne || !n || (dim!=2 && dim!=3) || space.domain.corners!=dim+1 ||
       opt.axis<0 || opt.axis>2 || (opt.section!=Section::Full && dim!=3) ||
       values.size()!=(opt.cellValues?ne:n) || (!arrows.empty() && arrows.size()!=(opt.cellArrows?ne:n)) ||
       (!displacement.empty() && displacement.size()!=n) || (displacement.empty() && (opt.scale!=0 || opt.original)) ||
       !std::isfinite(opt.position) || !std::isfinite(opt.scale))
        throw std::invalid_argument("Incompatible volume, field or deformation options.");
    FieldView out;
    std::vector<Sample> centers;
    const auto maximum=std::min<std::size_t>(opt.maxPoints,2000000);
    const bool cut=opt.section==Section::Cut, section=opt.section!=Section::Full;
    auto distance=[&](const Sample& s) {
        return (s.ref[opt.axis]-opt.position)*(opt.section==Section::Above?-1.:1.);
    };
    auto hit=[&](const Sample& a,const Sample& b) {
        const double da=distance(a),db=distance(b);
        auto m=blend(a,b,da/(da-db));
        m.ref[opt.axis]=opt.position;
        return m;
    };
    using Segment=std::array<Point,2>;
    std::set<Segment> wire;
    auto emit=[&](const Polygon& poly) {
        if(poly.size()<3) return;
        if(out.points.size()+poly.size()>maximum) throw std::length_error("Too many visible triangles for this view.");
        const auto base=static_cast<std::uint32_t>(out.points.size());
        Sample centre;
        for(std::size_t i=0;i<poly.size();++i) {
            const auto& v=poly[i];
            if(!std::isfinite(norm(v.x)) || !std::isfinite(v.value) || !std::isfinite(norm(v.arrow)))
                throw std::invalid_argument("Non-finite field sample.");
            out.points.push_back(v.x);
            out.scalars.push_back(v.value);
            if(opt.original && dim==3) {
                Segment edge{v.ref,poly[(i+1)%poly.size()].ref};
                if(edge[0]>edge[1]) std::swap(edge[0],edge[1]);
                wire.insert(edge);
            }
            if(!arrows.empty()) centre=blend(centre,v,1./double(i+1));
        }
        if(!arrows.empty()) centers.push_back(centre);
        for(std::uint32_t i=2;i<poly.size();++i) out.triangles.push_back({base,base+i-1,base+i});
    };
    auto triangle=[&](const Sample& a,const Sample& b,const Sample& c) {
        if(!section) { emit({a,b,c}); return; }
        Polygon poly;
        const Sample* last=&c;
        for(auto* next:{&a,&b,&c}) {
            if(distance(*last)*distance(*next)<0) uniquePush(poly,hit(*last,*next));
            if(distance(*next)<=0) uniquePush(poly,*next);
            last=next;
        }
        if(!poly.empty() && std::all_of(poly.begin(),poly.end(),[&](const auto& s){return !distance(s);})) return;
        emit(poly);
    };
    // Reject duplicate coplanar facets when the plane passes through a mesh layer.
    std::set<std::array<Point,3>> planar;
    auto slice=[&](std::array<Sample,4> tet) {
        Polygon p;
        int onPlane=0;
        for(int i=0;i<4;++i) {
            const auto& a=tet[i];
            if(!distance(a)) {uniquePush(p,a);++onPlane;}
            for(int j=0;j<i;++j) if(distance(a)*distance(tet[j])<0) uniquePush(p,hit(a,tet[j]));
        }
        if(p.size()<3) return;
        if(onPlane==3) {
            if(!cut && std::none_of(tet.begin(),tet.end(),[&](const auto& s){return distance(s)<0;})) return;
            std::array<Point,3> key{p[0].ref,p[1].ref,p[2].ref};
            std::sort(key.begin(),key.end());
            if(!planar.insert(key).second) return;
        }
        const int i=(opt.axis+1)%3,j=(opt.axis+2)%3;
        Point center{};
        for(const auto& v:p) for(int k:{i,j}) center[k]+=v.ref[k]/double(p.size());
        auto angle=[&](const Sample& v){return std::atan2(v.ref[j]-center[j],v.ref[i]-center[i]);};
        std::sort(p.begin(),p.end(),[&](const auto& a,const auto& b){return angle(a)<angle(b);});
        emit(p);
    };
    // Use connectivity here. Opposite local orientations can give different
    // last bits at the same physical edge, leaving spurious interior lines.
    auto edgeOf=[](const SpaceElement& e,int i,int j) {
        return EdgeKey{std::min(e.nodes[i],e.nodes[j]),std::max(e.nodes[i],e.nodes[j])};
    };
    std::map<EdgeKey,int> boundaries;
    if(dim==2 && opt.original) for(const auto& e:space.elements)
        for(int i=0;i<3;++i) ++boundaries[edgeOf(e,i,(i+1)%3)];
    std::map<Face,int> incidences;
    auto key=[](const SpaceElement& e,int i,int j,int k) {
        Face face{e.nodes[i],e.nodes[j],e.nodes[k]};
        std::sort(face.begin(),face.end());
        return face;
    };
    constexpr int faces[][3]={{0,1,2},{1,2,3},{2,3,0},{3,0,1}};
    if(dim==3 && !cut) for(const auto& e:space.elements)
        for(auto f:faces) ++incidences[key(e,f[0],f[1],f[2])];
    // A single refinement resolves the mid-edge degrees of freedom. This
    // is a display tessellation. Numerical probes still use the exact basis.
    const bool subdivide=space.order==2 || std::any_of(space.elements.begin(),space.elements.end(),
        [](const auto& e){return e.geometry.order==2;});
    for(std::size_t row=0;row<ne;++row) {
        if(check && !(row%128)) check();
        const auto& e=space.elements[row];
        if(e.count<dim+1 || e.count>10) throw std::invalid_argument("Invalid element.");
        std::array<Sample,10> v{};
        auto eval=[&](Bary b) {
            const auto basis=evaluateSpace(e,b);
            Sample s;
            s.ref=s.x=basis.point;
            if(opt.cellValues) s.value=values[row];
            if(!arrows.empty() && opt.cellArrows) s.arrow=arrows[row];
            for(int i=0;i<e.count;++i) {
                auto id=e.nodes[i];
                if(id>=n) throw std::invalid_argument("Invalid node.");
                if(!opt.cellValues) s.value+=basis.values[i]*values[id];
                for(int j=0;j<dim;++j) {
                    if(!displacement.empty()) s.x[j]+=opt.scale*basis.values[i]*displacement[id][j];
                    if(!arrows.empty() && !opt.cellArrows) s.arrow[j]+=basis.values[i]*arrows[id][j];
                }
            }
            return s;
        };
        for(int i=0;i<=dim;++i) {
            Bary b{}; b[i]=1; v[i]=eval(b);
            // Snap nodal positions to the stored reference coordinates.
            const auto p=space.points.at(e.nodes[i]);
            for(int k=0;k<dim;++k) v[i].x[k]=p[k]+(displacement.empty()?0:opt.scale*displacement[e.nodes[i]][k]);
            v[i].ref=p;
        }
        int mid[4][4]{},next=dim+1;
        if(subdivide) for(int i=0;i<=dim;++i) for(int j=0;j<i;++j) {
            Bary b{}; b[i]=b[j]=.5;
            mid[i][j]=mid[j][i]=next; v[next++]=eval(b);
        }
        if(dim==2 && opt.original) for(int i=0;i<3;++i) {
            const int j=(i+1)%3;
            if(boundaries.at(edgeOf(e,i,j))!=1) continue;
            if(subdivide) {
                wire.insert(Segment{v[i].ref,v[mid[i][j]].ref});
                wire.insert(Segment{v[mid[i][j]].ref,v[j].ref});
            } else wire.insert(Segment{v[i].ref,v[j].ref});
        }
        if(!cut) for(auto f:faces) {
            const int i=f[0],j=f[1],k=f[2];
            if(dim==3 && incidences.at(key(e,i,j,k))!=1) continue;
            if(!subdivide) triangle(v[i],v[j],v[k]);
            else {
                const auto &a=v[mid[i][j]],&b=v[mid[j][k]],&c=v[mid[k][i]];
                triangle(v[i],a,c); triangle(v[j],b,a); triangle(v[k],c,b); triangle(a,b,c);
            }
            if(dim==2) break;
        }
        if(section) {
            if(!subdivide) slice({v[0],v[1],v[2],v[3]});
            else {
                // 4..9 = 01,02,12,03,13,23, with diagonal 01-23.
                for(auto t:std::array<std::array<int,4>,8>{{{0,4,5,7},{1,4,6,8},{2,5,6,9},{3,7,8,9},
                    {4,9,5,6},{4,9,6,8},{4,9,8,7},{4,9,7,5}}}) slice({v[t[0]],v[t[1]],v[t[2]],v[t[3]]});
            }
        }
    }
    if(out.triangles.empty()) throw std::invalid_argument("Section does not intersect a visible area.");
    out.lines.assign(wire.begin(),wire.end());
    drawArrows(out,centers,opt.maxArrows,dim);
    if(out.lines.size()>500000 || out.points.size()+2*out.lines.size()>maximum)
        throw std::length_error("Reduce the displayed mesh size or number of arrows.");
    return out;
}
} // namespace penta::mp
