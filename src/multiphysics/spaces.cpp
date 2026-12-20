#include "penta/spaces.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
void require(bool b,const char* why) { if (!b) throw std::invalid_argument(why); }
void poll(const Check& check,Id i) {if (check && !(i%256)) check();}
EdgeKey key(const Domain& d,const Cell& c,int i,int j) {
    const Id a=d.vertices.at(c.nodes.at(i)),b=d.vertices.at(c.nodes.at(j));
    return {std::min(a,b),std::max(a,b)};
}
double distance(const Point& a,const Point& b) {
    return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
}
} // namespace

BasisPoint evaluateSpace(const SpaceElement& e,const Bary& b) {
    const auto p=mapGeometry(e.geometry,b);
    const int d=e.geometry.dim;
    const auto all=lagrange(d,e.order,b,p.gradients);
    BasisPoint q;
    q.measure=p.measure; q.point=p.point; q.normal=p.normal;
    for (int i=0;i<=d;++i) {
        q.values[i]=all.values[i];
        q.gradients[i]=all.gradients[i];
    }
    // The trace on a P1/P2 edge is linear. Statically eliminate its
    // midpoint by assigning half of the quadratic bubble to each vertex.
    if (e.order==2) {
        int n=0;
        for (int i=0;i<=d;++i) for (int j=i+1;j<=d;++j,++n) {
            const int slot=e.edgeSlots[n],k=n+d+1;
            if (slot<0) {
                for (int v:{i,j}) {
                    q.values[v]+=.5*all.values[k];
                    for (int l=0;l<3;++l) q.gradients[v][l]+=.5*all.gradients[k][l];
                }
            } else {
                require(slot>d && slot<e.count && slot<10,"Invalid quadratic edge slot.");
                q.values[slot]=all.values[k];
                q.gradients[slot]=all.gradients[k];
            }
        }
    }
    return q;
}

Space buildSpace(const Component& c,const Domain& d,int order,const Check& check) {
    return buildSpace(c,d,std::span<const int>(&order,1),check);
}
Space buildSpace(const Component& c,const Domain& d,std::span<const int> orders,const Check& check) {
    require(!d.elements.empty() && d.dimension==c.mesh.dimension &&
            d.corners>=2 && d.corners<=4 && d.points.size()==d.vertices.size() &&
            (orders.size()==1 || orders.size()==d.elements.size()),"Invalid finite element space or order count.");
    const double scale=scaleToSI(c.lengthUnit,"m");
    const int dim=d.corners-1;
    Space space;
    space.domain=d;
    space.points=d.points;
    space.elements.resize(d.elements.size());
    std::map<EdgeKey,int> degree;
    for (Id row=0;row<d.elements.size();++row) {
        poll(check,row);
        const auto order=orders.size()==1?orders.front():orders[row];
        require(order==1 || order==2,"Expected polynomial order 1 or 2.");
        space.order=std::max(space.order,order);
        space.elements[row].order=order;
        const auto& cell=d.elements[row].cell;
        for (int i=0;i<=dim;++i) for (int j=i+1;j<=dim;++j) {
            auto [it,inserted]=degree.emplace(key(d,cell,i,j),order);
            if (!inserted) it->second=std::min(it->second,order);
        }
    }
    for (Id row=0;row<d.elements.size();++row) {
        poll(check,row);
        const auto& cell=d.elements[row].cell;
        auto& e=space.elements[row];
        auto& g=e.geometry;
        e.count=dim+1;
        g.dim=dim;
        g.thickness=d.thickness;
        g.order=c.mesh.midpoints.empty()?1:2;
        for (int i=0;i<=dim;++i) {
            e.nodes[i]=cell.nodes[i];
            g.nodes[i]=d.points.at(cell.nodes[i]);
        }
        int edge=0;
        for (int i=0;i<=dim;++i) for (int j=i+1;j<=dim;++j,++edge) {
            const auto pair=key(d,cell,i,j);
            Point& p=g.nodes[dim+1+edge];
            auto pos=c.mesh.midpoints.find(pair);
            for (int k=0;k<3;++k)
                p[k]=pos==c.mesh.midpoints.end()?std::midpoint(g.nodes[i][k],g.nodes[j][k]):pos->second[k]*scale;
            if (degree.at(pair)==2) {
                auto [it,fresh]=space.edges.emplace(pair,space.points.size());
                if (fresh) space.points.push_back(p);
                e.edgeSlots[edge]=e.count;
                e.nodes[e.count++]=it->second;
            }
        }
        validateGeometry(g);
    }
    space.weights.resize(space.points.size());
    long double total=0;
    for (Id row=0;row<d.elements.size();++row) {
        poll(check,row);
        auto& e=space.elements[row];
        for (const auto& q:quadrature(dim,e.geometry.order==1?5:7)) {
            const auto p=evaluateSpace(e,q.bary);
            const double w=q.weight*p.measure;
            e.measure+=w;
            for (int j=0;j<e.count;++j) space.weights[e.nodes[j]]+=p.values[j]*w;
        }
        total+=e.measure;
    }
    space.measure=double(total);
    require(space.measure>0 && std::isfinite(space.measure),"Unrepresentable finite element measure.");
    if (check) check();
    return space;
}

std::pair<std::size_t,Bary> locate(const Space& s,const Point& position,const Check& check) {
    for (auto x:position) require(std::isfinite(x),"Invalid finite element probe point.");
    for (Id row=0;row<s.elements.size();++row) {
        poll(check,row);
        const auto& g=s.elements[row].geometry;
        const auto d=g.dim;
        require(d>=1 && d<=3,"Invalid geometry for probe.");
        Bary b{};
        std::fill_n(b.begin(),d+1,1./(d+1));
        double scale=0;
        for (int k=1;k<=d;++k) scale=std::max(scale,distance(g.nodes[0],g.nodes[k]));
        // Guard Newton against distant points on curved cells. The exact
        // quadratic map lies in the hull of the degree 2 Bernstein controls.
        bool possible=true;
        for (int k=0;k<3 && possible;++k) {
            double lo=g.nodes[0][k],hi=lo;
            for (int i=1;i<=d;++i) {lo=std::min(lo,g.nodes[i][k]); hi=std::max(hi,g.nodes[i][k]);}
            if (g.order==2) {
                int n=d+1;
                for (int i=0;i<=d;++i) for (int j=i+1;j<=d;++j,++n) {
                    const double x=2*g.nodes[n][k]-std::midpoint(g.nodes[i][k],g.nodes[j][k]);
                    lo=std::min(lo,x); hi=std::max(hi,x);
                }
            }
            possible=position[k]>=lo-scale*1e-10 && position[k]<=hi+scale*1e-10;
        }
        if (!possible) continue;
        for (int step=0;step<24;++step) {
            const auto p=mapGeometry(g,b);
            if (distance(p.point,position)<=scale*1e-11 &&
                *std::min_element(b.begin(),b.begin()+d+1)>=-1e-10) return {row,b};
            const Bary old=b;
            double change=0;
            for (int i=0;i<=d;++i) {
                for (int k=0;k<3;++k) b[i]+=p.gradients[i][k]*(position[k]-p.point[k]);
                change=std::max(change,std::abs(b[i]-old[i]));
            }
            if (change<1e-14 || *std::min_element(b.begin(),b.begin()+d+1)<-.4) break;
        }
    }
    throw std::out_of_range("Probe outside the finite element support.");
}

double probe(const Space& s,std::span<const double> values,const Point& x,const Check& check) {
    require(s.points.size()==values.size(),"Expected one value for each finite element DOF.");
    const auto [row,b]=locate(s,x,check);
    const auto& e=s.elements.at(row);
    const auto p=evaluateSpace(e,b);
    long double result=0;
    for (int i=0;i<e.count;++i) result+=p.values[i]*values[e.nodes[i]];
    require(std::isfinite(double(result)),"Nonfinite finite element probe.");
    return double(result);
}

double integrate(const Space& s,std::span<const double> values,const Check& check) {
    require(values.size()==s.points.size() && values.size()==s.weights.size(),"Invalid finite element integrand size.");
    long double result=0;
    for (Id i=0;i<s.weights.size();++i) {
        poll(check,i);
        result+=static_cast<long double>(s.weights[i])*values[i];
    }
    require(std::isfinite(double(result)),"Unrepresentable finite element integral.");
    return double(result);
}
double average(const Space& s,std::span<const double> values,const Check& check) {
    require(s.measure>0,"Empty finite element support.");
    return integrate(s,values,check)/s.measure;
}
} // namespace penta::mp
