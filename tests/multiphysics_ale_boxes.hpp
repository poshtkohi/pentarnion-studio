#pragma once
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <iostream>
#include "penta/mp.hpp"

namespace ale_test {
using namespace penta::mp;
using Id=std::size_t;
inline void expect(bool ok,const char* what) { if(!ok) throw std::runtime_error(what); }
inline void near(double a,double b,double tolerance=1.e-9) {
    if(!(std::abs(a-b)<=tolerance)) {
        std::cerr<<"Expected "<<b<<" got "<<a<<" tolerance "<<tolerance<<'\n';
        throw std::runtime_error("ALE verification mismatch.");
    }
}
template<class F> void rejects(F f) {
    try { f(); }
    catch(const std::exception&) { return; }
    throw std::runtime_error("Expected rejection.");
}

// Uniform simplex subdivisions with independent fluid and solid resolution.
inline Component box(int d,Id n,double x0=0) {
    Component c;
    c.mesh.dimension=d;
    auto& m=c.mesh;
    for(Id k=0;k<=(d==2?0:n);++k) for(Id j=0;j<=n;++j) for(Id i=0;i<=n;++i)
        m.vertices.push_back({x0+double(i)/n,double(j)/n,double(k)/n});
    for(Id k=0;k<(d==2?1:n);++k) for(Id j=0;j<n;++j) for(Id i=0;i<n;++i) {
        const Id a=i+(n+1)*(j+(n+1)*k);
        std::array<Id,3> step={1,n+1,(n+1)*(n+1)};
        do {
            Cell e{{a}};
            for(int r=0;r<d;++r) e.nodes[r+1]=e.nodes[r]+step[r];
            m.cells.push_back(e);
            for(int skip=0;skip<=d;++skip) {
                Facet f;
                int index=0;
                for(int r=0;r<=d;++r) if(r!=skip) f.nodes[index++]=e.nodes[r];
                for(int r=0;r<d;++r) for(int v=0;v<2;++v) {
                    bool found=true;
                    for(int z=0;z<d;++z) if(m.vertices[f.nodes[z]][r]!=v+(r==0?x0:0)) found=false;
                    if(found) {
                        f.tag=r?3:1+v;
                        m.boundary.push_back(f);
                    }
                }
            }
        } while(std::next_permutation(step.begin(),step.begin()+d));
    }
    c.selections={{"left",Entity::Boundary,{1},{}},{"right",Entity::Boundary,{2},{}},
                  {"sides",Entity::Boundary,{3},{}},{"all",Entity::Boundary,{1,2,3},{}}};
    return c;
}
} // namespace ale_test
