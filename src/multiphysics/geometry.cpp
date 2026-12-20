#include "penta/geometry.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Jacobian=std::array<Point,3>; // derivative columns
using Patch=std::array<Jacobian,4>;

void require(bool ok,const char* message) {if (!ok) throw std::invalid_argument(message);}
void validate(const Geometry& e) {
    require(e.dim>=1 && e.dim<=3 && (e.order==1 || e.order==2) &&
            e.thickness>0 && std::isfinite(e.thickness),"Invalid simplex geometry.");
}
Point delta(const Point& a,const Point& b) {return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
double dot(const Point& a,const Point& b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
Point cross(const Point& a,const Point& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
Point mul(Point a,double s) {for (auto& x:a) x*=s; return a;}
double norm(const Point& a) {return std::hypot(a[0],a[1],a[2]);}
Point midpoint(const Point& a,const Point& b) {
    return {std::midpoint(a[0],b[0]),std::midpoint(a[1],b[1]),std::midpoint(a[2],b[2])};
}
EdgeKey key(Id i,Id j) {return {std::min(i,j),std::max(i,j)};}

// Use the affine chord plus P2 edge displacements. This form also
// avoids subtracting absolute world coordinates in each derivative.
Jacobian mapping(const Geometry& e,const Bary& b,Point& point) {
    Jacobian j{};
    point=e.nodes[0];
    for (int i=0;i<e.dim;++i) {
        j[i]=delta(e.nodes[i+1],e.nodes[0]);
        for (int k=0;k<3;++k) point[k]+=b[i+1]*j[i][k];
    }
    if (e.order==2) {
        int n=e.dim+1;
        for (int i=0;i<=e.dim;++i) for (int l=i+1;l<=e.dim;++l,++n) {
            const auto offset=mul(delta(e.nodes[n],midpoint(e.nodes[i],e.nodes[l])),4.);
            for (int k=0;k<3;++k) {
                point[k]+=b[i]*b[l]*offset[k];
                j[l-1][k]+=b[i]*offset[k];
                if (i) j[i-1][k]+=b[l]*offset[k];
                else for (int r=0;r<e.dim;++r) j[r][k]-=b[l]*offset[k];
            }
        }
    }
    return j;
}

// A P2 map has affine derivative columns. Bound every oriented determinant
// by multilinearity over the convex hull of each column on this patch.
// Bisect along the largest derivative variation for inconclusive bounds.
void oriented(const Patch& p,int d,const Point& axis,int depth) {
    constexpr auto msg="Folded or unresolved curved element. Reduce the CAD mesh size or use linear geometry.";
    double low=1.e300;
    for (int i=0;i<=d;++i) for (int j=0;j<=(d>1?d:0);++j)
        for (int k=0;k<=(d>2?d:0);++k) {
            double det=d==1?dot(p[i][0],axis):
                dot(cross(p[i][0],p[j][1]),d==2?axis:p[k][2]);
            require(std::isfinite(det),msg);
            if ((d<2 || i==j) && (d<3 || i==k)) require(det>1.e-13,msg);
            low=std::min(low,det);
        }
    if (low>1.e-13) return;
    require(depth>0,msg);
    int a=0,b=1;
    double variance=0;
    for (int i=0;i<=d;++i) for (int j=i+1;j<=d;++j) {
        double v=0;
        for (int k=0;k<d;++k) {
            const auto u=delta(p[i][k],p[j][k]); v+=dot(u,u);
        }
        if (v>variance) {variance=v; a=i; b=j;}
    }
    Patch half=p;
    for (int j=0;j<d;++j) half[a][j]=midpoint(p[a][j],p[b][j]);
    oriented(half,d,axis,depth-1);
    half[b]=half[a]; half[a]=p[a];
    oriented(half,d,axis,depth-1);
}
} // namespace

GeometryPoint mapGeometry(const Geometry& e,const Bary& b) {
    validate(e);
    GeometryPoint out;
    auto j=mapping(e,b,out.point);
    auto& [a,v,w]=j;
    const double h=std::max({norm(a),norm(v),norm(w)});
    require(std::isfinite(h) && h>0,"Invalid geometric scale.");
    for (auto& col:j) col=mul(col,1/h);
    auto& g=out.gradients;
    double det=0;
    if (e.dim==1) {
        det=dot(a,a);
        g[1]=a;
        // The right-hand normal for a planar edge. A space curve has no
        // unique normal, so use the same horizontal convention off the XY plane.
        const double xy=std::hypot(a[0],a[1]);
        out.normal=xy>0?Point{a[1]/xy,-a[0]/xy,0}:Point{1,0,0};
        out.measure=h*std::sqrt(det)*e.thickness;
    } else if (e.dim==2) {
        const auto n=cross(a,v);
        det=dot(n,n);
        out.normal=mul(n,1/std::sqrt(det));
        g[1]=cross(v,n); g[2]=cross(n,a);
        out.measure=h*h*std::sqrt(det)*.5*e.thickness;
    } else {
        g[1]=cross(v,w); g[2]=cross(w,a); g[3]=cross(a,v);
        det=dot(a,g[1]);
        out.measure=h*h*h*std::abs(det)/6;
    }
    require(std::isfinite(out.measure) && out.measure>0 && std::isfinite(1/det/h),"Degenerate isoparametric map.");
    for (int i=1;i<=e.dim;++i) {
        g[i]=mul(g[i],1/det/h);
        for (int k=0;k<3;++k) g[0][k]-=g[i][k];
    }
    return out;
}

void validateGeometry(const Geometry& e) {
    validate(e);
    const auto d=e.dim;
    Geometry affine=e;
    affine.order=1;
    Point x;
    const auto chord=mapping(affine,{},x);
    const double h=std::max({norm(chord[0]),norm(chord[1]),norm(chord[2])});
    require(h>0 && std::isfinite(h),"Degenerate geometric element.");
    auto axis=d==1?chord[0]:cross(chord[0],chord[1]);
    require(norm(axis)>0,"Degenerate affine hull.");
    axis=mul(axis,1/norm(axis));
    const bool reverse=d==3 && dot(axis,chord[2])<0;
    Patch p{};
    for (int i=0;i<=d;++i) {
        Bary b{}; b[i]=1;
        p[i]=mapping(e,b,x);
        for (auto& col:p[i]) col=mul(col,1/h);
        if (reverse) p[i][2]=mul(p[i][2],-1);
    }
    oriented(p,d,axis,12);
}

void curveChildren(const Mesh& old,Refinement& r,const Check& check) {
    if (old.midpoints.empty()) return;
    const auto d=old.dimension;
    require((d==2 || d==3) && r.mesh.dimension==d && r.parents.size()==r.mesh.vertices.size()
        && r.cellParents.size()==r.mesh.cells.size(),"Inconsistent curved refinement tables.");
    for (Id i=0;i<r.parents.size();++i) {
        const auto [a,b]=r.parents[i];
        if (auto it=old.midpoints.find(key(a,b));it!=old.midpoints.end()) r.mesh.vertices[i]=it->second;
    }
    r.mesh.midpoints.clear();
    for (Id row=0;row<r.mesh.cells.size();++row) {
        if (check && !(row%256)) check();
        const auto& nodes=old.cells.at(r.cellParents[row]).nodes;
        const auto& child=r.mesh.cells[row].nodes;
        std::array<Bary,4> refs{};
        Geometry parent,sub;
        parent.dim=sub.dim=d;
        parent.order=sub.order=2;
        for (int i=0;i<=d;++i) {
            parent.nodes[i]=old.vertices.at(nodes[i]);
            sub.nodes[i]=r.mesh.vertices.at(child[i]);
            for (auto v:r.parents.at(child[i])) {
                auto j=std::find(nodes.begin(),nodes.begin()+d+1,v);
                require(j!=nodes.begin()+d+1,"Child node is outside its parent.");
                refs[i][j-nodes.begin()]+=.5;
            }
        }
        int n=d+1;
        for (int i=0;i<=d;++i) for (int j=i+1;j<=d;++j,++n) {
            auto it=old.midpoints.find(key(nodes[i],nodes[j]));
            parent.nodes[n]=it==old.midpoints.end()?midpoint(parent.nodes[i],parent.nodes[j]):it->second;
        }
        n=d+1;
        for (int i=0;i<=d;++i) for (int j=i+1;j<=d;++j,++n) {
            const auto [it,fresh]=r.mesh.midpoints.try_emplace(key(child[i],child[j]));
            if (fresh) {
                Bary b{};
                for (int k=0;k<=d;++k) b[k]=.5*(refs[i][k]+refs[j][k]);
                mapping(parent,b,it->second);
            }
            sub.nodes[n]=it->second;
        }
        validateGeometry(sub);
    }
    if (check) check();
}
} // namespace penta::mp
