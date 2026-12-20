#include "penta/observables.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id = std::size_t;
int checks=0;
const auto first=std::array<Id,1>{0},second=std::array<Id,1>{1};

void require(bool ok,const char* diagnostic) {
    ++checks;
    if (!ok) throw std::runtime_error(diagnostic);
}

void close(double x,double y) {
    require(std::abs(x-y)<=2e-13*(1+std::abs(y)),"Observable mismatch.");
}

void rejects(auto fn) {
    try { fn(); }
    catch (const std::invalid_argument&) { ++checks; return; }
    throw std::runtime_error("Expected invalid observable rejection.");
}

Mesh square() {
    return {2,{{0,0},{1,0},{1,1},{0,1}},{{{0,1,2},3},{{3,2,0},2}},
            {{{0,1},1},{{1,2},2},{{2,3},3},{{3,0},4}},{{{2,0},7}}};
}

std::vector<double> affine(const Domain& d) {
    std::vector<double> data;
    for (const auto& p : d.points) data.push_back(1+2*p[0]-3*p[1]+4*p[2]);
    return data;
}

void planar() {
    const auto m=square();
    const auto d=buildDomain(m,Entity::Region,std::array<Id,2>{1,0},0.25);
    const auto a=buildDomain(m,Entity::Region,first,0.25);
    const auto b=buildDomain(m,Entity::Region,second,0.25);
    const auto side=buildDomain(m,Entity::Interface,{},0.25);
    const auto outer=buildDomain(m,Entity::Boundary,{},0.25);
    const auto x=affine(d);
    close(integrate(d,x),0.125);
    close(average(d,x),0.5);
    close(probe(d,x,{0.8,0.1}),2.3);
    close(probe(d,x,{0.25,0.75}),-0.75);
    close(probe(a,affine(a),{0.5,0.5}),0.5);
    close(probe(b,affine(b),{0.5,0.5}),0.5);
    close(probe(d,x,{1,0}),3);
    close(probe(d,x,{0,1}),-2);
    rejects([&]{ probe(a,affine(a),{0.25,0.75}); });
    rejects([&]{ probe(d,x,{0.5,0.5,0.1}); });
    rejects([&]{ probe(side,affine(side),{0.5,0.50001}); });
    rejects([&]{ probe(outer,affine(outer),{0.5,0.5}); });

    auto u=affine(a);
    auto w=affine(b);
    for (auto& q : w) q-=3;
    const auto seam=trace(a,side,u);
    require(seam==std::vector<double>{0,1},"Trace order differs from interface order.");
    require(trace(d,side,x)==seam,"Continuous trace differs from restricted trace.");
    require(trace(d,outer,x)==affine(outer),"Exterior trace mismatch.");
    close(probe(side,seam,{0.25,0.25}),0.75);
    close(integrate(side,seam),std::sqrt(2.)/8);
    close(average(side,seam),0.5);
    for (double j : jump(a,b,side,u,w)) close(j,3);
    for (double j : jump(b,a,side,w,u)) close(j,-3);
    for (double j : jump(d,d,side,x,x)) close(j,0);
    rejects([&]{ jump(a,a,side,u,u); });
    rejects([&]{ jump(a,b,outer,u,w); });

    const std::array<Point,1> j{{{2,-3,0}}};
    close(outwardFlux(a,side,j),-1.25);
    close(outwardFlux(b,side,j),1.25);
    // The full domain uses reversed cell order. Each loaded cell contributes
    // only through its own exterior facets.
    const std::array<Point,2> both{{{5,4,0},{2,-3,0}}};
    close(outwardFlux(d,outer,both),1);
    close(outwardFlux(d,outer,std::array<Point,2>{j[0],j[0]}),0);
    rejects([&]{ outwardFlux(d,side,both); });
    rejects([&]{ outwardFlux(a,outer,j); });
    rejects([&]{ outwardFlux(a,side,both); });
}

void spatial() {
    Mesh m{3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{1,1,1}},
           {{{0,1,2,3},7},{{3,1,4,2},8}},{{{0,1,2},1}},{{{1,2,3},9}}};
    const auto a=buildDomain(m,Entity::Region,first);
    const auto b=buildDomain(m,Entity::Region,second);
    const auto u=affine(a),v=affine(b);
    close(average(a,u),1.75);
    close(integrate(a,u),1.75/6);
    close(probe(a,u,{0.1,0.2,0.3}),1.8);
    close(probe(b,v,{0.5,0.5,0.5}),2.5);
    const std::array<Point,1> flux{{{2,3,4}}};
    close(outwardFlux(a,buildDomain(m,Entity::Boundary),flux),-2);
    auto& ids=m.interfaces[0].nodes;
    do {
        const auto side=buildDomain(m,Entity::Interface);
        const auto s=trace(a,side,u);
        close(average(side,s),2);
        close(integrate(side,s),std::sqrt(3.));
        close(probe(side,s,{0.25,0.25,0.5}),2.75);
        for (double j : jump(a,b,side,u,v)) close(j,0);
        close(outwardFlux(a,side,flux),4.5);
        close(outwardFlux(b,side,flux),-4.5);
        rejects([&]{probe(side,s,{0.25,0.25,0.49});});
    } while (std::next_permutation(ids.begin(),ids.end()));
    for (auto& p : m.vertices) for (double& x : p) x*=1e-7;
    const auto film=buildDomain(m,Entity::Interface);
    close(probe(film,affine(film),{2.5e-8,2.5e-8,5e-8}),1+1.75e-7);
    rejects([&]{probe(film,affine(film),{2.5e-8,2.5e-8,5.001e-8});});
}

void histories() {
    const auto mesh=square();
    const auto d=buildDomain(mesh,Entity::Region,std::array<Id,2>{1,0},0.25);
    const auto side=buildDomain(mesh,Entity::Interface,{},0.25);
    const auto checkHistory=[](const Domain& support,const Point& p) {
        const auto base=affine(support);
        constexpr Id frames=31;
        std::vector<double> samples;
        for (double value:base) for (Id frame=0; frame<frames; ++frame)
            samples.push_back(value+0.5*static_cast<double>(frame));
        // A repeated per-frame search and validation would poll twice per frame.
        Id polls=0;
        const auto history=probeHistory(support,samples,frames,p,[&]{ ++polls; });
        require(history.size()==frames && polls<frames,"Expected a single probe search across all samples.");
        for (Id frame=0; frame<frames; ++frame) {
            auto column=base;
            for (Id i=0; i<column.size(); ++i) column[i]=samples[i*frames+frame];
            close(history[frame],probe(support,column,p));
        }
        require(probeHistory(support,base,1,p)==std::vector<double>{probe(support,base,p)},
                "Single-frame history differs from scalar probe.");
    };
    checkHistory(d,{0.8,0.1});
    checkHistory(d,{0.2,0.8});
    checkHistory(side,{0.2,0.2});
    const auto x=affine(d);
    rejects([&]{ probeHistory(d,x,0,{0,0}); });
    rejects([&]{ probeHistory(d,x,std::numeric_limits<Id>::max(),{0,0}); });
    rejects([&]{ probeHistory(d,x,2,{0,0}); });
    rejects([&]{ probeHistory(d,x,1,{2,2}); });
    rejects([&]{ auto y=x; y[0]=std::numeric_limits<double>::infinity(); probeHistory(d,y,1,{1,0}); });
    struct Cancel {};
    try { probeHistory(d,x,1,{0,0},[]{throw Cancel{};}); }
    catch (const Cancel&) { ++checks; return; }
    throw std::runtime_error("History probe ignored cancellation.");
}

void failures() {
    auto m=square();
    const auto a=buildDomain(m,Entity::Region,first);
    const auto s=buildDomain(m,Entity::Interface);
    const auto x=affine(a);
    rejects([&]{ integrate(a,{}); });
    rejects([&]{ average({},{}); });
    rejects([&]{ trace(a,a,x); });
    rejects([&]{ probe(a,x,{0,std::numeric_limits<double>::infinity()}); });
    rejects([&]{ auto y=x; y[0]=std::numeric_limits<double>::quiet_NaN(); integrate(a,y); });
    rejects([&]{ trace(a,buildDomain(m,Entity::Interface,{},2),x); });
    m.vertices[2][0]=1.001;
    rejects([&]{ trace(a,buildDomain(m,Entity::Interface),x); });
    rejects([&]{ auto invalid=s; invalid.elements[0].owners={1,noDomainIndex}; trace(a,invalid,x); });
    rejects([&]{ auto invalid=s; invalid.elements[0].cell.nodes[0]=100; trace(a,invalid,x); });
    rejects([&]{ auto invalid=a; invalid.elementOf[0]=10; trace(invalid,s,x); });
    rejects([&]{ auto invalid=a; invalid.weights[0]=0; average(invalid,x); });
    struct Cancel {};
    try { probe(a,x,{0.1,0.1},[]{throw Cancel{};}); }
    catch (const Cancel&) { ++checks; return; }
    throw std::runtime_error("Cancellation was lost.");
}
} // namespace

int main() {
    try {
        planar();
        spatial();
        histories();
        failures();
        std::cout<<checks<<" observables checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
