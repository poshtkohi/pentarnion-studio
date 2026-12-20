#include <penta/gizmo.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace penta::mp::gizmo {
namespace {
constexpr Point unit[]={{1,0,0},{0,1,0},{0,0,1}};
constexpr Handle axes[]={Handle::X,Handle::Y,Handle::Z};
constexpr Handle planes[]={Handle::XY,Handle::YZ,Handle::ZX};
constexpr double minAxis=0.20,minPlane=0.12;
template<class V> double dot(const V& a,const V& b) {
    double d=0;
    for(std::size_t i=0;i<a.size();++i) d+=a[i]*b[i];
    return d;
}
template<class V> V offset(V p,double k,const V& v) {
    for(std::size_t i=0;i<p.size();++i) p[i]+=k*v[i];
    return p;
}
template<class V> V diff(V a,const V& b) {return offset(a,-1,b);}
template<class V> bool finite(const V& a) {
    return std::all_of(a.begin(),a.end(),[](double x){return std::isfinite(x);});
}
Point cross(Point a,Point b){
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
double det(Pixel a,Pixel b){return a[0]*b[1]-a[1]*b[0];}
bool valid(const Frame& f) {
    return finite(f.pivot) && finite(f.screen) && finite(f.right) && finite(f.up) && finite(f.eye)
        && f.scale>0 && std::isfinite(f.scale) && f.length>0 && std::isfinite(f.length);
}
Pixel direction(const Frame& f,int i){return {f.right[i],-f.up[i]};}

// Coordinates in an obliquely projected pair of world axes. Avoid
// unbounded drag speeds as the shared plane turns edge-on.
std::optional<Pixel> inPlane(Pixel x,Pixel u,Pixel v) {
    const double d=det(u,v);
    if(std::abs(d)<minPlane) return {};
    return Pixel{det(x,v)/d,det(u,x)/d};
}
double fraction(Pixel pos,Pixel a,Pixel b) {
    const Pixel ab=diff(b,a);
    const double n=dot(ab,ab);
    return n>0 ? std::clamp(dot(diff(pos,a),ab)/n,0.,1.) : 0;
}
double squared(Pixel a,Pixel b) {
    Pixel d=diff(a,b);
    return dot(d,d);
}

// A screen-space search works for both orthographic rendering in 3D
// and planar sketches. For coincident projections choose the nearest
// feature to the camera. Surface hits interpolate depth barycentrically.
std::optional<Point> target(const Frame& f,Pixel pos,const Settings& s,
                            std::span<const scene::Body> bodies,
                            std::span<const std::size_t> excluded) {
    if(!(s.tolerance>=0 && std::isfinite(s.tolerance))) return {};
    double best=s.tolerance*s.tolerance,depth=-std::numeric_limits<double>::infinity();
    std::optional<Point> result;
    auto consider=[&](Point p,double distance) {
        if(!finite(p) || !std::isfinite(distance) || distance>best+1e-10) return;
        const double z=dot(diff(p,f.pivot),f.eye);
        if(distance>=best-1e-10 && z<=depth) return;
        best=distance;
        depth=z;
        result=p;
    };
    std::vector<bool> skip(bodies.size());
    for(auto i:excluded) if(i<skip.size()) skip[i]=true;
    for(std::size_t i=0;i<bodies.size();++i) {
        if(skip[i]) continue;
        const auto& b=bodies[i];
        const auto& p=b.points;
        if(s.snap==Snap::Vertex) {
            for(Point v:p) consider(v,squared(project(f,v),pos));
        } else if(s.snap==Snap::Edge) {
            for(auto [j,k]:b.edges) {
                if(j>=p.size() || k>=p.size()) continue;
                const Pixel a=project(f,p[j]),c=project(f,p[k]);
                double t=fraction(pos,a,c);
                const Point v=diff(p[k],p[j]);
                if(squared(a,c)<1e-12 && dot(v,f.eye)>0) t=1;
                consider(offset(p[j],t,v),squared(pos,offset(a,t,diff(c,a))));
            }
        } else if(s.snap==Snap::Surface) {
            for(auto [j,k,l]:b.triangles) {
                if(j>=p.size() || k>=p.size() || l>=p.size()) continue;
                const Pixel a=project(f,p[j]),u=diff(project(f,p[k]),a),
                            v=diff(project(f,p[l]),a),w=diff(pos,a);
                const double d=det(u,v);
                if(std::abs(d)<1e-12) continue;
                const double x=det(w,v)/d,y=det(u,w)/d;
                if(x>=-1e-10 && y>=-1e-10 && x+y<=1+1e-10)
                    consider(offset(offset(p[j],x,diff(p[k],p[j])),y,diff(p[l],p[j])),0);
            }
        }
    }
    return result;
}
double nearest(double x,double step) {
    if(!(step>0 && std::isfinite(step))) return x;
    const double rounded=std::round(x/step)*step;
    return std::isfinite(rounded)?rounded:x;
}
} // namespace

Point apply(const Transform& t,Point p) {
    if(t.mode==Mode::Move) return offset(p,1,t.delta);
    const Point v=diff(p,t.pivot);
    if(t.mode==Mode::Scale) return offset(t.pivot,t.factor,v);
    const double n=std::sqrt(dot(t.axis,t.axis));
    if(!(n>0)) return p;
    const Point a=offset(Point{},1/n,t.axis);
    const double c=std::cos(t.angle);
    return offset(offset(offset(t.pivot,c,v),std::sin(t.angle),cross(a,v)),(1-c)*dot(a,v),a);
}

Pixel project(const Frame& f,Point p) {
    const Point r=diff(p,f.pivot);
    return {f.screen[0]+dot(f.right,r)*f.scale,f.screen[1]-dot(f.up,r)*f.scale};
}

std::vector<Path> paths(const Frame& f,Mode mode) {
    std::vector<Path> out;
    if(!valid(f)) return out;
    for(int i=0;i<3;++i) {
        if(mode==Mode::Rotate) {
            if((f.planar && i!=2) || std::abs(f.eye[i])<minPlane) continue;
            const Pixel u=direction(f,(i+1)%3),v=direction(f,(i+2)%3);
            Path ring{axes[i],{}};
            constexpr int n=96;
            ring.points.reserve(n+1);
            for(int j=0;j<n;++j) {
                double a=2*std::numbers::pi*j/n;
                ring.points.push_back(offset(offset(f.screen,f.length*std::cos(a),u),f.length*std::sin(a),v));
            }
            ring.points.push_back(ring.points.front());
            out.push_back(std::move(ring));
        } else {
            if(f.planar && i==2) continue;
            const auto u=direction(f,i);
            if(dot(u,u)<minAxis*minAxis) continue;
            out.push_back({axes[i],{f.screen,offset(f.screen,f.length,u)}});
        }
    }
    if(mode==Mode::Move) {
        for(int i=0;i<(f.planar?1:3);++i) {
            const auto u=direction(f,i),v=direction(f,(i+1)%3);
            if(std::abs(det(u,v))<minPlane) continue;
            auto corner=[&](double x,double y){return offset(offset(f.screen,f.length*x,u),f.length*y,v);};
            out.push_back({planes[i],{corner(.19,.19),corner(.39,.19),corner(.39,.39),corner(.19,.39)}});
        }
        out.push_back({Handle::Center,{f.screen}});
    }
    return out;
}

Handle pick(const Frame& f,Mode mode,Pixel pos,double tolerance,double labelOffset) {
    if(!valid(f) || !finite(pos) || !std::isfinite(tolerance) || tolerance<0) return Handle::None;
    double best=tolerance*tolerance;
    if(mode==Mode::Move && squared(f.screen,pos)<=best) return Handle::Center;
    if(mode==Mode::Scale && squared(f.screen,pos)<=best) return Handle::None;
    Handle choice=Handle::None;
    for(const auto& path:paths(f,mode)) {
        const auto& p=path.points;
        if(p.size()==4) {
            const auto x=diff(pos,p[0]),u=diff(p[1],p[0]),v=diff(p[3],p[0]);
            const double d=det(u,v);
            if(d==0) continue;
            const double a=det(x,v)/d,b=det(u,x)/d;
            if(a>=0 && a<=1 && b>=0 && b<=1) return path.handle;
            continue;
        }
        for(std::size_t j=1;j<p.size();++j) {
            auto a=p[j-1],b=p[j];
            if(mode==Mode::Move && labelOffset>0 && std::isfinite(labelOffset)) {
                const auto axis=diff(b,a);
                const auto length=std::sqrt(dot(axis,axis));
                if(length>0) b=offset(b,labelOffset/length,axis);
            }
            double distance=squared(pos,offset(a,fraction(pos,a,b),diff(b,a)));
            if(distance<=best) {choice=path.handle;best=distance;}
        }
    }
    return choice;
}

Drag drag(const Frame& f,Mode mode,Handle h,Pixel start,Pixel current,
          const Settings& s,std::span<const scene::Body> bodies,
          std::span<const std::size_t> excluded) {
    Drag result;
    auto& t=result.transform;
    t.mode=mode;
    if(!valid(f) || !finite(start) || !finite(current) || h==Handle::None) return result;
    t.pivot=f.pivot;
    if(current==start) return result;
    const int axis=h==Handle::X?0:h==Handle::Y?1:h==Handle::Z?2:-1;
    const int plane=h==Handle::XY?0:h==Handle::YZ?1:h==Handle::ZX?2:-1;
    if(mode==Mode::Rotate) {
        if(axis<0 || (f.planar && axis!=2)) return result;
        t.axis=unit[axis];
        const Pixel u=direction(f,(axis+1)%3),v=direction(f,(axis+2)%3);
        const auto a=inPlane(diff(start,f.screen),u,v),b=inPlane(diff(current,f.screen),u,v);
        if(!a || !b || dot(*a,*a)<1.e-12 || dot(*b,*b)<1.e-12) return result;
        t.angle=std::atan2(det(*a,*b),dot(*a,*b));
        if(s.snap!=Snap::Off) t.angle=nearest(t.angle,s.angle);
        if(!std::isfinite(t.angle)) t.angle=0;
        return result;
    }
    if(f.planar && (axis==2 || plane>0)) return result;
    if(mode==Mode::Scale) {
        const Pixel r=diff(start,f.screen);
        if(axis<0 || dot(r,r)<1.e-12) return result;
        double k=dot(diff(current,f.screen),r)/dot(r,r);
        if(s.snap!=Snap::Off) k=1+nearest(k-1,s.factor);
        if(std::isfinite(k)) t.factor=std::clamp(k,1.e-3,1.e3);
        return result;
    }
    const Pixel d=diff(current,start);
    std::array<bool,3> free{};
    if(axis>=0) {
        const Pixel u=direction(f,axis);
        if(dot(u,u)<minAxis*minAxis) return result;
        free[axis]=true;
        t.delta[axis]=dot(d,u)/(f.scale*dot(u,u));
    } else if(plane>=0 || (h==Handle::Center && f.planar)) {
        const int i=std::max(plane,0),j=(i+1)%3;
        const auto xy=inPlane(d,direction(f,i),direction(f,j));
        if(!xy) return result;
        free[i]=free[j]=true;
        t.delta[i]=(*xy)[0]/f.scale;
        t.delta[j]=(*xy)[1]/f.scale;
    } else if(h==Handle::Center) {
        free.fill(true);
        t.delta=offset(offset(Point{},d[0]/f.scale,f.right),-d[1]/f.scale,f.up);
    } else return result;
    if(s.snap==Snap::Grid) {
        for(int i=0;i<3;++i) if(free[i])
            t.delta[i]=nearest(f.pivot[i]+t.delta[i],s.grid)-f.pivot[i];
    } else if(s.snap!=Snap::Off) {
        result.target=target(f,current,s,bodies,excluded);
        if(result.target) for(int i=0;i<3;++i) if(free[i])
            t.delta[i]=(*result.target)[i]-f.pivot[i];
    }
    if(!finite(t.delta)) {t.delta={};result.target.reset();}
    return result;
}
} // namespace penta::mp::gizmo
