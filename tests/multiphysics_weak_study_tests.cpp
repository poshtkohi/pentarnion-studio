#include <penta/weak_study.hpp>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using V=std::vector<double>;
void expect(bool test) { if(!test) throw std::runtime_error("Weak study check failed"); }
void near(double a,double b,double tol=1e-8) { expect(std::abs(a-b)<tol); }
void reject(auto fn) {
    try { fn(); } catch(const std::exception&) { return; }
    throw std::runtime_error("Expected weak study rejection");
}
WeakBlock sheet(std::string name,std::string initial,std::string value,bool fine=false) {
    WeakBlock b;
    auto& c=b.component;
    c.name="part_"+name;
    c.mesh={2,{{0,0},{1,0},{1,1},{0,1}},{{{0,1,2},1},{{0,2,3},1}},
            {{{0,1},1},{{1,2},2},{{2,3},3},{{3,0},4}}, {}};
    if(fine) {
        c.mesh.vertices.push_back({.5,.5});
        c.mesh.cells={{{0,1,4},1},{{1,2,4},1},{{2,3,4},1},{{3,0,4},1}};
    }
    c.selections={{"edge",Entity::Boundary,{1},{}}};
    b.plan.fields={{name,initial}};
    b.plan.terms={{name,value}};
    return b;
}
}
int main() {
    WeakStudy m;
    m.blocks={sheet("u","1","u^3-load")};
    m.blocks.front().plan.parameters={{"load",1,"1"}};
    m.continuation="load"; m.parameters={1,8,27};
    m.checkTangent=true;
    for(auto method:{"newton","segregated","newton_krylov"}) {
        m.solver.method=method;
        auto s=solveWeakStudy(m);
        expect(s.frames.size()==3);
        for(std::size_t k=0;k<3;++k) {
            for(double value:s.frames[k].solve.values) near(value,double(k+1));
            expect(s.frames[k].tangentError<1e-7);
        }
    }
    m.parameters.clear(); m.continuation.clear();
    m.sensitivity="load"; m.increment=.0001;
    auto result=solveWeakStudy(m);
    for(double v:result.sensitivity) near(v,1./3,1.e-5);
    reject([&]{solveWeakStudy(m,[]{throw std::runtime_error("cancel");});});
    m.increment=0;
    reject([&]{solveWeakStudy(m);});

    WeakStudy coupled;
    coupled.blocks={sheet("a","2","a_t"),sheet("b","0","b_t",true)};
    coupled.times={0,.25,.5};
    coupled.links={{"a","b",1}};
    coupled.checkTangent=true;
    auto fixed=solveWeakStudy(coupled);
    auto& last=fixed.frames.back();
    near(last.solve.values[0],1+1./2.25);
    near(last.solve.values[4],1-1./2.25);
    near(last.linkRates.front(),2./2.25);
    near(last.linkDefects.front(),0);
    expect(last.tangentError<1.e-7 && fixed.offsets==std::vector<std::size_t>({0,4,9}));
    coupled.restart={{"a",V(4,1+1./1.5)},{"b",V(5,1-1./1.5)}};
    coupled.times={.25,.5};
    near(solveWeakStudy(coupled).frames.back().solve.values[0],last.solve.values[0]);
    coupled.restart["b"][1]=std::nan("");
    reject([&]{solveWeakStudy(coupled);});
    coupled.restart.erase("b");
    reject([&]{solveWeakStudy(coupled);});
    coupled.restart.clear();
    coupled.times={0,.5};
    coupled.adaptive=true;
    auto s=solveWeakStudy(coupled);
    expect(s.rejected>0 && s.steps>1);
    near(s.frames.back().solve.values[0],1+std::exp(-1.),.01);
    for(auto& frame:s.frames)
        near(std::inner_product(s.weights.begin(),s.weights.end(),frame.solve.values.begin(),0.),2);
    coupled.adaptive=false;
    coupled.links[0].sourceBoundary=coupled.links[0].targetBoundary="edge";
    auto edge=solveWeakStudy(coupled);
    near(edge.frames.back().linkDefects[0],0);
    expect(edge.frames.back().tangentError<1e-7);
    coupled.links[0]={"a","b",1,"one_way"};
    auto driven=solveWeakStudy(coupled);
    near(driven.frames.back().solve.values[0],2);
    near(driven.frames.back().solve.values[4],2./3);
    coupled.links[0].mode="mean";
    coupled.blocks.front().plan.fields[0].initial="1+x";
    near(solveWeakStudy(coupled).frames.back().solve.values[4],.5);
    coupled.links[0].target="absent";
    reject([&]{solveWeakStudy(coupled);});
    coupled.links.clear();
    coupled.times={0,0};
    reject([&]{solveWeakStudy(coupled);});
    std::cout<<"Weak study solvers, exchange, adaptive steps and restart passed\n";
}
