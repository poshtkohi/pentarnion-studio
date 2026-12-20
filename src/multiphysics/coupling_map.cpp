#include "penta/coupling_map.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Real=long double;
using Row=std::array<Real,4>;
constexpr Real snap=128*std::numeric_limits<double>::epsilon();
constexpr Real coverageTolerance=1.e-9L;
constexpr Id maxElements=250000,maxEntries=3000000,maxPairs=10000000;

void need(bool ok,const char* reason) {
    if(!ok) throw std::invalid_argument(reason);
}
double checked(Real x) {
    const double y=static_cast<double>(x);
    need(std::isfinite(y),"Coupling value overflow.");
    return y;
}
void poll(const Check& check,Id i) {
    if(check && i%128==0) check();
}
bool close(Real actual,Real expected) {
    return std::abs(actual-expected)<=coverageTolerance*std::abs(expected);
}

struct Box {
    Point lo,hi;
    bool touches(const Box& other,double eps) const {
        for(int d=0;d<3;++d)
            if(lo[d]>other.hi[d]+eps || hi[d]<other.lo[d]-eps) return false;
        return true;
    }
    void include(const Point& p) {
        for(int d=0;d<3;++d) {
            lo[d]=std::min(lo[d],p[d]);
            hi[d]=std::max(hi[d],p[d]);
        }
    }
};

std::vector<Box> boxes(const Domain& d,const Check& check) {
    need(!d.points.empty() && d.points.size()<=maxElements && d.points.size()==d.weights.size() &&
         !d.elements.empty() && d.elements.size()<=maxElements,
         "Invalid or oversized P1 domain for transfer.");
    need(d.measure>0 && std::isfinite(d.measure) && d.thickness>0 && std::isfinite(d.thickness),
         "Invalid physical domain measure.");
    for(Id i=0;i<d.points.size();++i) {
        poll(check,i);
        need(d.weights[i]>0 && std::isfinite(d.weights[i]),"Invalid P1 weight.");
        for(double x:d.points[i]) need(std::isfinite(x),"Nonfinite mesh coordinate.");
    }
    std::vector<Box> out;
    out.reserve(d.elements.size());
    for(const auto& e:d.elements) {
        poll(check,out.size());
        need(e.measure>0 && std::isfinite(e.measure),"Invalid element measure.");
        const auto& p=d.points.at(e.cell.nodes[0]);
        auto& box=out.emplace_back(Box{p,p});
        for(int i=0;i<d.corners;++i) {
            box.include(d.points.at(e.cell.nodes[i]));
            for(double x:e.gradients[i]) need(std::isfinite(x),"Nonfinite basis gradient.");
        }
    }
    return out;
}

// Bounding volume tree keeps clipping local even on independent meshes.
struct Tree {
    struct Node {Box bounds; Id begin,end,left=0,right=0;};
    std::vector<Node> nodes;
    std::vector<Id> order;
    const std::vector<Box>& boxes;
    explicit Tree(const std::vector<Box>& b,const Check& check):order(b.size()),boxes(b) {
        std::iota(order.begin(),order.end(),Id{0});
        build(0,order.size(),check);
    }
    Id build(Id begin,Id end,const Check& check) {
        poll(check,nodes.size());
        Box bounds=boxes[order[begin]];
        for(Id i=begin+1;i<end;++i) {
            bounds.include(boxes[order[i]].lo);
            bounds.include(boxes[order[i]].hi);
        }
        const Id id=nodes.size();
        nodes.push_back({bounds,begin,end});
        if(end-begin>8) {
            int d=0;
            for(int j=1;j<3;++j)
                if(bounds.hi[j]-bounds.lo[j]>bounds.hi[d]-bounds.lo[d]) d=j;
            const Id mid=std::midpoint(begin,end);
            auto centre=[&](Id k){return std::midpoint(boxes[k].lo[d],boxes[k].hi[d]);};
            std::nth_element(order.begin()+begin,order.begin()+mid,order.begin()+end,
                [&](Id i,Id j){return centre(i)<centre(j) || (centre(i)==centre(j) && i<j);});
            nodes[id].left=build(begin,mid,check);
            nodes[id].right=build(mid,end,check);
        }
        return id;
    }
    template<class Func>
    void visit(Id id,const Box& b,double eps,const Func& f) const {
        const auto& n=nodes[id];
        if(!n.bounds.touches(b,eps)) return;
        if(n.left) {
            visit(n.left,b,eps,f);
            visit(n.right,b,eps,f);
        } else for(Id i=n.begin;i<n.end;++i) if(boxes[order[i]].touches(b,eps)) f(order[i]);
    }
};

// Every cut vertex carries basis values on BOTH meshes. Interpolation in
// barycentric coordinates keeps tiny meshes independent of their SI scale.
struct Vertex {
    Row src{},dst{};
    void add(const Vertex& v,Real a) {
        for(int i=0;i<4;++i) {
            src[i]+=a*v.src[i]; dst[i]+=a*v.dst[i];
        }
    }
};
using Polygon=std::vector<Vertex>;

Vertex crossing(const Vertex& a,const Vertex& b,int k) {
    const auto u=a.src[k]/(a.src[k]-b.src[k]);
    Vertex out;
    out.add(a,1-u);
    out.add(b,u);
    out.src[k]=0;
    return out;
}

Polygon cut(const Polygon& face,int k) {
    Polygon poly;
    const Vertex* a=&face.back();
    for(const Vertex& b:face) {
        if((a->src[k]<0 && b.src[k]>0) || (a->src[k]>0 && b.src[k]<0))
            poly.push_back(crossing(*a,b,k));
        if(b.src[k]>=0) poly.push_back(b);
        a=&b;
    }
    return poly;
}

using Block=std::array<Row,4>;

// The integral of two affine functions over a simplex with n vertices is
// measure * ((sum f)(sum g) + sum(f*g)) / (n*(n+1)).
void accumulate(Block& block,const std::array<Vertex,4>& p,int n) {
    Row a{},b{},c{},u{},v{};
    for(int j=0;j<n;++j) {
        a[j]=p[1].dst[j]-p[0].dst[j];
        b[j]=p[2].dst[j]-p[0].dst[j];
        c[j]=p[3].dst[j]-p[0].dst[j];
        for(int i=0;i<n;++i) {
            u[j]+=p[i].dst[j]; v[j]+=p[i].src[j];
        }
    }
    // Fraction of the target simplex, using its own reference coordinates.
    const Real w=n==2?a[1]:n==3?a[1]*b[2]-a[2]*b[1]:
        a[1]*(b[2]*c[3]-b[3]*c[2])-a[2]*(b[1]*c[3]-b[3]*c[1])+a[3]*(b[1]*c[2]-b[2]*c[1]);
    const Real factor=std::abs(w)/(n*(n+1));
    for(int j=0;j<n;++j) for(int k=0;k<n;++k) {
        Real m=u[j]*v[k];
        for(int i=0;i<n;++i) m+=p[i].dst[j]*p[i].src[k];
        block[j][k]+=factor*m;
    }
}

void clipTet(Block& block,const Polygon& p) {
    std::vector<Polygon> faces{{p[0],p[1],p[2]},{p[0],p[1],p[3]},
                               {p[0],p[2],p[3]},{p[1],p[2],p[3]}};
    for(int k=0;k<4;++k) {
        bool inside=false,outside=false;
        for(const auto& face:faces) for(const auto& u:face) {
            inside|=u.src[k]>0; outside|=u.src[k]<0;
        }
        if(!inside) return;
        if(!outside) continue;
        Polygon cap;
        std::vector<Polygon> clipped;
        for(const auto& f:faces) {
            auto g=cut(f,k);
            if(g.size()<3) continue;
            for(const auto& v:g) if(std::abs(v.src[k])<=snap) {
                auto same=[&](const Vertex& w) {
                    for(int j=0;j<4;++j) if(std::abs(v.dst[j]-w.dst[j])>snap) return false;
                    return true;
                };
                if(std::none_of(cap.begin(),cap.end(),same)) cap.push_back(v);
            }
            clipped.push_back(std::move(g));
        }
        if(cap.size()>=3) {
            // Any two independent barycentric coordinates on this source
            // face give a planar chart, including vertical caps.
            const int i=(k+1)%4,j=(k+2)%4;
            Vertex mid;
            for(const auto& v:cap) mid.add(v,1.L/cap.size());
            auto angle=[&](const Vertex& v){return std::atan2(v.src[j]-mid.src[j],v.src[i]-mid.src[i]);};
            std::sort(cap.begin(),cap.end(),[&](const auto& a,const auto& b){return angle(a)<angle(b);});
            clipped.push_back(std::move(cap));
        }
        faces=std::move(clipped);
    }
    // The polytope is convex. Connect every boundary triangle to one
    // interior point. Absolute determinants make winding immaterial.
    Vertex centre;
    for(const auto& f:faces) for(const auto& v:f) centre.add(v,1.L/(f.size()*faces.size()));
    for(const auto& f:faces) for(Id i=2;i<f.size();++i)
        accumulate(block,{centre,f[0],f[i-1],f[i]},4);
}

Block intersection(const Domain& src,const DomainElement& a,const Domain& dst,const DomainElement& b) {
    const int n=src.corners;
    const auto& origin=src.points[a.cell.nodes[0]];
    Polygon p(n);
    for(int i=0;i<n;++i) {
        const auto& x=dst.points[b.cell.nodes[i]];
        auto& v=p[i];
        v.dst[i]=1;
        v.src[0]=1;
        for(int j=1;j<n;++j) {
            for(int k=0;k<3;++k) v.src[j]+=(Real(x[k])-origin[k])*a.gradients[j][k];
            v.src[0]-=v.src[j];
        }
        // Overlaps of elements on different supporting planes or lines
        // have zero surface measure. Reject parallel but displaced patches.
        if(n==src.dimension) {
            Real error=0,scale=0;
            for(int k=0;k<3;++k) {
                Real gap=Real(x[k])-origin[k];
                scale=std::max(scale,std::abs(gap));
                for(int j=1;j<n;++j) {
                    const Real delta=Real(src.points[a.cell.nodes[j]][k])-origin[k];
                    gap-=v.src[j]*delta;
                    scale=std::max(scale,std::abs(delta));
                }
                error=std::max(error,std::abs(gap));
            }
            if(error>1.e-11L*scale) return {};
        }
        for(int j=0;j<n;++j) if(std::abs(v.src[j])<=snap) v.src[j]=0;
    }
    for(int j=0;j<n;++j)
        if(std::none_of(p.begin(),p.end(),[&](const Vertex& v){return v.src[j]>0;})) return {};
    Block block{};
    if(n==2) {
        for(int k=0;k<2;++k) {
            if(p[0].src[k]<0) p[0]=crossing(p[0],p[1],k);
            if(p[1].src[k]<0) p[1]=crossing(p[0],p[1],k);
        }
        accumulate(block,{p[0],p[1]},2);
    } else if(n==3) {
        for(int k=0;k<3 && p.size()>=3;++k) p=cut(p,k);
        for(Id i=2;i<p.size();++i) accumulate(block,{p[0],p[i-1],p[i]},3);
    } else clipTet(block,p);
    return block;
}

// If P1 spaces coincide, preserve nodal values even after reordering.
// Equal vertex sets alone are insufficient, since a different diagonal
// changes the interpolant in the interior of a quadrilateral.
std::vector<Id> matching(const Domain& source,const Domain& target,const Check& check) {
    const Id n=source.points.size();
    if(n!=target.points.size() || source.elements.size()!=target.elements.size()) return {};
    std::vector<Id> order(n);
    if(source.points==target.points && source.weights==target.weights &&
       std::equal(source.elements.begin(),source.elements.end(),target.elements.begin(),
           [](const auto& u,const auto& v){return u.cell.nodes==v.cell.nodes;})) {
        std::iota(order.begin(),order.end(),0);
        return order;
    }
    std::map<Point,Id> ids;
    for(Id i=0;i<n;++i) {
        poll(check,i);
        if(!ids.emplace(source.points[i],i).second) return {};
    }
    for(Id i=0;i<n;++i) {
        poll(check,i);
        const auto p=ids.find(target.points[i]);
        if(p==ids.end() || !close(source.weights[p->second],target.weights[i])) return {};
        order[i]=p->second;
        ids.erase(p);
    }
    using Signature=std::array<Id,4>;
    std::map<Signature,Id> counts;
    const auto corners=source.corners;
    for(const auto& e:source.elements) {
        poll(check,counts.size());
        Signature ids{};
        std::copy_n(e.cell.nodes.begin(),corners,ids.begin());
        std::sort(ids.begin(),ids.end());
        ++counts[ids];
    }
    for(const auto& e:target.elements) {
        poll(check,counts.size());
        Signature ids{};
        for(int k=0;k<corners;++k) ids[k]=order[e.cell.nodes[k]];
        std::sort(ids.begin(),ids.end());
        auto it=counts.find(ids);
        if(it==counts.end()) return {};
        if(--it->second==0) counts.erase(it);
    }
    return order;
}

void validate(const CouplingMap& p) {
    need(p.offsets.size()==p.targetWeights.size()+1 && p.offsets.front()==0 &&
         p.offsets.back()==p.columns.size() && p.columns.size()==p.weights.size() &&
         std::is_sorted(p.offsets.begin(),p.offsets.end()),"Invalid CSR map structure.");
    for(Id j:p.columns) need(j<p.sourceWeights.size(),"Invalid coupling column.");
}
} // namespace

CouplingMap couplingMap(const Domain& source,const Domain& target,const Check& check) {
    if(check) check();
    const int n=source.corners;
    need((source.dimension==2 || source.dimension==3) && source.dimension==target.dimension &&
         (n==source.dimension || n==source.dimension+1) && n==target.corners,
         "Use P1 regions or traces of equal dimension.");
    const auto a=boxes(source,check),b=boxes(target,check);
    need(close(source.measure,target.measure) && close(source.thickness,target.thickness),
         "Source and target must have equal measure and thickness.");
    CouplingMap p;
    p.sourceWeights=source.weights;
    p.targetWeights=target.weights;
    p.offsets.push_back(0);
    // Identity on the same mesh avoids unnecessary smoothing.
    p.columns=matching(source,target,check);
    if(!p.columns.empty()) {
        p.weights.assign(p.columns.size(),1.);
        p.offsets.resize(p.columns.size()+1);
        std::iota(p.offsets.begin(),p.offsets.end(),0);
        return p;
    }
    const Tree tree(a,check);
    const auto& root=tree.nodes.front().bounds;
    double eps=0;
    for(int i=0;i<3;++i) eps=std::max(eps,1.e-12*(root.hi[i]-root.lo[i]));
    std::vector<std::map<Id,Real>> rows(target.points.size());
    std::vector<Real> covered(a.size(),0);
    Id entries=0,pairs=0;
    for(Id i=0;i<b.size();++i) {
        poll(check,i);
        const auto& t=target.elements[i];
        Real area=0;
        tree.visit(0,b[i],eps,[&](Id j) {
            poll(check,pairs);
            need(++pairs<=maxPairs,"Too many candidate intersections for mesh coupling.");
            const auto& s=source.elements[j];
            const auto block=intersection(source,s,target,t);
            for(int r=0;r<n;++r) for(int c=0;c<n;++c) {
                const Real w=block[r][c]*t.measure;
                if(w<=0) continue;
                area+=w;
                covered[j]+=w;
                auto [it,added]=rows[t.cell.nodes[r]].try_emplace(s.cell.nodes[c],0.L);
                it->second+=w;
                if(added) need(++entries<=maxEntries,"Too many coefficients in coupling map.");
            }
        });
        need(close(area,t.measure),"Coupling meshes must cover the same region or surface exactly once.");
    }
    for(Id j=0;j<a.size();++j) need(close(covered[j],source.elements[j].measure),
                                    "Incomplete source coverage in coupling map.");
    p.weights.reserve(entries);
    p.columns.reserve(entries);
    std::vector<Real> sums(source.points.size());
    for(Id i=0;i<rows.size();++i) {
        poll(check,i);
        Real sum=0;
        for(const auto& [j,w]:rows[i]) {
            p.columns.push_back(j);
            p.weights.push_back(checked(w/p.targetWeights[i]));
            sum+=w;
            sums[j]+=w;
        }
        need(close(sum,p.targetWeights[i]),"Inconsistent target nodal measure.");
        p.offsets.push_back(p.columns.size());
    }
    for(Id j=0;j<sums.size();++j) need(close(sums[j],p.sourceWeights[j]),"Inconsistent source nodal measure.");
    return p;
}

std::vector<double> CouplingMap::apply(std::span<const double> source) const {
    validate(*this);
    need(source.size()==sourceWeights.size(),"Wrong number of source coefficients.");
    std::vector<double> out(targetWeights.size());
    for(Id i=0;i<out.size();++i) {
        Real sum=0;
        for(Id j=offsets[i];j<offsets[i+1];++j) sum+=Real(weights[j])*source[columns[j]];
        out[i]=checked(sum);
    }
    return out;
}

std::vector<double> CouplingMap::transpose(std::span<const double> targetLoads) const {
    validate(*this);
    need(targetLoads.size()==targetWeights.size(),"Wrong number of target loads.");
    std::vector<Real> sum(sourceWeights.size());
    for(Id i=0;i<targetLoads.size();++i)
        for(Id j=offsets[i];j<offsets[i+1];++j) sum[columns[j]]+=Real(weights[j])*targetLoads[i];
    std::vector<double> out(sum.size());
    std::transform(sum.begin(),sum.end(),out.begin(),checked);
    return out;
}

double CouplingMap::defect(std::span<const double> source,std::span<const double> target) const {
    need(source.size()==sourceWeights.size() && target.size()==targetWeights.size(),"Mismatched audit field sizes.");
    Real net=0;
    for(Id i=0;i<target.size();++i) net+=Real(targetWeights[i])*target[i];
    for(Id j=0;j<source.size();++j) net-=Real(sourceWeights[j])*source[j];
    return checked(net);
}
} // namespace penta::mp
