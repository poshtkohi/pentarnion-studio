#include "penta/estimation.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <utility>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Vector=std::array<long double,3>;

void require(bool valid,const char* message) {
    if (!valid) throw std::invalid_argument(message);
}

void poll(const Check& check,Id i) {
    if (check && i%1024==0) check();
}

bool finite(const Point& p) {
    return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]);
}

double indicator(long double x) {
    const auto value=static_cast<double>(x);
    require(std::isfinite(value),"Nonfinite spatial indicator.");
    return value;
}

long double length(const Point& p) {
    return std::hypot(static_cast<long double>(p[0]),p[1],p[2]);
}

long double diameter(const Domain& d,const Id* nodes,int count) {
    long double h=0;
    for (int i=1;i<count;++i) for (int j=0;j<i;++j) {
        const auto& a=d.points[nodes[i]];
        const auto& b=d.points[nodes[j]];
        const auto l=std::hypot(static_cast<long double>(a[0])-b[0],
                                static_cast<long double>(a[1])-b[1],
                                static_cast<long double>(a[2])-b[2]);
        require(l>0 && std::isfinite(l),"Invalid edge in spatial indicator.");
        h=std::max(h,l);
    }
    return h;
}

void validate(const Domain& d,const Solution& u,const Check& check) {
    const auto n=d.elements.size();
    require((d.dimension==2 || d.dimension==3) &&
            (d.location==Entity::Region || d.location==Entity::Boundary || d.location==Entity::Interface) &&
            d.corners==d.dimension+(d.location==Entity::Region ? 1 : 0) &&
            d.measure>0 && std::isfinite(d.measure) && !d.points.empty() && n,
            "Invalid domain for spatial estimation.");
    require(u.points.size()==d.points.size() && u.values.size()==d.points.size() &&
            u.cells.size()==n && u.cellSource.size()==n && u.flux.size()==n,
            "Supply one scalar per node and one source and flux per domain element.");
    for (Id i=0;i<d.points.size();++i) {
        poll(check,i);
        require(u.points[i]==d.points[i] && finite(d.points[i]) && std::isfinite(u.values[i]),
                "Mismatched coordinates or nonfinite nodal data for spatial estimation.");
    }
}

struct Patch {
    long double weight=0;
    Vector gradient{};
    void add(long double w,const Vector& g) {
        weight+=w;
        for (int j=0;j<3;++j) gradient[j]+=(g[j]-gradient[j])*(w/weight);
    }
};
// Distinct material tags meeting at a node have independent recovered traces.
using Patches=std::map<std::pair<Id,int>,Patch>;

Vector gradient(const DomainElement& e,const Solution& u,int corners) {
    Vector result{};
    // Subtract the first value to retain exact zero for constant fields.
    const auto& nodes=e.cell.nodes;
    for (int i=1;i<corners;++i) {
        const long double du=static_cast<long double>(u.values[nodes[i]])-u.values[nodes[0]];
        for (int j=0;j<3;++j) result[j]+=du*e.gradients[i][j];
    }
    return result;
}

double recovery(const DomainElement& e,const Vector& g,int corners,const Patches& patches) {
    // The P1 mass matrix on an n-corner simplex is |K|*(I+11^T)/(n*(n+1)).
    Vector total{};
    long double squared=0;
    for (int i=0;i<corners;++i) {
        const auto& recovered=patches.at({e.cell.nodes[i],e.cell.tag}).gradient;
        for (int j=0;j<3;++j) {
            const auto difference=recovered[j]-g[j];
            total[j]+=difference;
            squared+=difference*difference;
        }
    }
    for (const auto x:total) squared+=x*x;
    return indicator(std::sqrt(e.measure*squared/(corners*(corners+1))));
}

struct Side {
    std::array<Id,3> nodes{noDomainIndex,noDomainIndex,noDomainIndex};
    Id element;
    int opposite;
};

// The gradient of the shape function opposite a face points into its
// element. On folded surfaces the two outward co-normals need not be parallel.
long double normalFlux(const DomainElement& e,int opposite,const Point& flux) {
    const auto& g=e.gradients[opposite];
    long double inward=0;
    for (int k=0;k<3;++k) inward+=static_cast<long double>(g[k])*flux[k];
    return -inward/length(g);
}

void accumulateJumps(const Domain& d,const Solution& u,std::vector<Side>& sides,
                     std::vector<double>& jump,const Check& check) {
    std::sort(sides.begin(),sides.end(),[](const auto& a,const auto& b){return a.nodes<b.nodes;});
    const int dim=d.corners-1; // dimension of the support
    Id groups=0;
    for (Id i=0;i<sides.size();++i) {
        poll(check,groups++);
        if (i+1==sides.size() || sides[i].nodes!=sides[i+1].nodes) continue;
        const auto& a=sides[i];
        const auto& b=sides[++i];
        require(i+1==sides.size() || sides[i+1].nodes!=a.nodes,"Nonmanifold spatial indicator support.");
        const auto& ka=d.elements[a.element];
        const auto& kb=d.elements[b.element];
        const auto h=dim==1 ? (diameter(d,ka.cell.nodes.data(),2)+diameter(d,kb.cell.nodes.data(),2))/2
                            : diameter(d,a.nodes.data(),dim);
        // Opposite shape gradient magnitude is inverse altitude. Using the
        // support measure here retains planar thickness, including at a point.
        const auto area=length(ka.gradients[a.opposite])*ka.measure*dim;
        const auto q=normalFlux(ka,a.opposite,u.flux[a.element])
                    +normalFlux(kb,b.opposite,u.flux[b.element]);
        const auto contribution=std::sqrt(h*area/2)*q;
        for (const auto row:{a.element,b.element})
            jump[row]=indicator(std::hypot(jump[row],contribution));
    }
}
} // namespace

SpatialIndicators estimateSpatial(const Domain& d,const Solution& u,const Check& check) {
    if (check) check();
    validate(d,u,check);
    SpatialIndicators result;
    const Id count=d.elements.size();
    result.residual.resize(count);
    result.jump.resize(count);
    result.recovery.resize(count);
    Patches patches;
    std::vector<Side> sides;
    sides.reserve(count*d.corners);
    for (Id row=0;row<count;++row) {
        poll(check,row);
        const auto& e=d.elements[row];
        const auto& nodes=e.cell.nodes;
        require(e.measure>0 && std::isfinite(e.measure) && e.cell.tag>0 && e.cell.tag==u.cells[row].tag &&
                std::isfinite(u.cellSource[row]) && finite(u.flux[row]),"Invalid spatial element data.");
        for (int i=0;i<d.corners;++i) {
            require(nodes[i]<d.points.size() && nodes[i]==u.cells[row].nodes[i],
                    "Spatial solution connectivity differs from the domain.");
            require(finite(e.gradients[i]) && length(e.gradients[i])>0,"Invalid P1 shape gradient.");
        }
        const auto h=diameter(d,nodes.data(),d.corners);
        result.residual[row]=indicator(h*std::sqrt(e.measure)*std::abs(u.cellSource[row]));
        const auto g=gradient(e,u,d.corners);
        for (int i=0;i<d.corners;++i) {
            patches[{nodes[i],e.cell.tag}].add(e.measure,g);
            auto& side=sides.emplace_back();
            side.element=row;
            side.opposite=i;
            int k=0;
            for (int j=0;j<d.corners;++j) if (j!=i) side.nodes[k++]=nodes[j];
            std::sort(side.nodes.begin(),side.nodes.end());
        }
    }
    for (Id row=0;row<count;++row) {
        poll(check,row);
        const auto& e=d.elements[row];
        result.recovery[row]=recovery(e,gradient(e,u,d.corners),d.corners,patches);
    }
    accumulateJumps(d,u,sides,result.jump,check);
    if (check) check();
    return result;
}
} // namespace penta::mp
