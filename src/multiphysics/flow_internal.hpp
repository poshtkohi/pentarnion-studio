#pragma once
#include "penta/flow.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp::flow_detail {
using Id=std::size_t;
inline void need(bool b,const char* why) { if (!b) throw std::invalid_argument(why); }
inline void poll(const Check& check,Id i=0) { if (check && i%32==0) check(); }
inline double dot(const Point& a,const Point& b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline void add(Point& a,double s,const Point& b) {for (int k=0;k<3;++k) a[k]+=s*b[k];}
inline Point axis(int k) {Point a{}; a[k]=1; return a;}
inline void validate(const Point& a,int d) {
    for(int k=0;k<3;++k) need(std::isfinite(a[k]) && (k<d || !a[k]),"Expected a finite vector matching the flow dimension.");
}

struct Frame {
    Point value{};
    std::array<Point,3> free{},fixed{};
    int nfree=0,nfixed=0;
    Id first=0;
};
struct Face {
    Id owner=0;
    std::array<int,3> local{};
    int opposite=-1;
    Bary volumeBary(const Bary& b,int d) const {
        Bary v{};
        for(int j=0;j<d;++j) v[local[j]]=b[j];
        return v;
    }
    BasisPoint evaluate(const SpaceElement& e,const SpaceElement& vol,const Bary& b) const {
        auto q=evaluateSpace(e,b);
        const auto inward=mapGeometry(vol.geometry,volumeBary(b,vol.geometry.dim)).gradients[opposite];
        if(dot(q.normal,inward)>0) for(auto& v:q.normal) v=-v;
        return q;
    }
};
struct System {
    Space volume,surface;
    std::vector<Face> faces;
    std::vector<Id> material,pressureColumns,gauges,components;
    std::vector<Frame> frames;
    std::vector<Point> loads;
    Id nv=0,n=0,groups=0;
    int dim=0,degree=5;
};
System prepare(const Component&,const FlowStudy&,const FlowStep&,const Check&,bool solving=true);
struct Viscosity { double mu, derivative; }; // d(mu) / d(shear rate squared)
Viscosity viscosity(const FlowRegion&,double shear2,const Point&,double time);
struct Sample {
    Point velocity{};
    Tensor gradient{},twiceStrain{};
    double divergence=0,shear2=0,pressure=0;
    Sample(const SpaceElement& e,const Bary& b,const BasisPoint& q,
           std::span<const Point> u,std::span<const double> p) {
        const int d=e.geometry.dim;
        for(int i=0;i<=d;++i) pressure+=b[i]*p[e.nodes[i]];
        for(int i=0;i<e.count;++i) {
            const auto& v=u[e.nodes[i]];
            add(velocity,q.values[i],v);
            for(int j=0;j<d;++j) for(int k=0;k<d;++k)
                gradient[3*j+k]+=v[j]*q.gradients[i][k];
        }
        for(int j=0;j<d;++j) {
            divergence+=gradient[3*j+j];
            for(int k=0;k<d;++k) {
                const double g=gradient[3*j+k]+gradient[3*k+j];
                twiceStrain[3*j+k]=g;
                shear2+=.5*g*g;
            }
        }
    }
};
void results(System&&,const FlowStudy&,const FlowStep&,FlowSolution&,const Check&);
} // namespace penta::mp::flow_detail
