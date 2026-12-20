// A second application can supply its own mesh and property callbacks.
#include <penta/weak_study.hpp>
#include <penta/material_laws.hpp>
#include <penta/verification.hpp>
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    WeakStudy study;
    auto& block=study.blocks.emplace_back();
    block.component.name="sheet";
    block.component.mesh={2,{{0,0},{1,0},{1,1},{0,1},{.5,.5}},
        {{{0,1,4},1},{{1,2,4},1},{{2,3,4},1},{{3,0,4},1}},
        {{{0,1},1},{{1,2},1},{{2,3},1},{{3,0},1}}};
    block.component.selections={{"rim",Entity::Boundary,{1},{}}};
    MaterialLibrary library;
    MaterialLaw conductivity;
    conductivity.name="kappa";
    conductivity.unit="W/(m*K)";
    conductivity.formula="1+0.01*(T-300)";
    library.add(conductivity);

    // T = 300 + 10 x makes div(k grad T) = 1 everywhere.
    auto& plan=block.plan;
    plan.fields={{"temp","300",Entity::Region,{},false,"K"}};
    plan.properties.push_back({"kappa","temp",[library](Point x,double,double T){
        double slope=0;
        double k=library.evaluate("kappa","W/(m*K)",T,x,&slope);
        return std::pair{k,slope};
    }});
    plan.terms={{"temp","1",{"kappa*temp_x","kappa*temp_y",""}}};
    plan.fixed={{"temp","rim","300+10*x"}};
    study.checkTangent=true;
    auto result=solveWeakStudy(study);
    const auto& frame=result.frames.back();
    const auto report=verifyField(result.spaces[0].domain,frame.solve.values,
                                  [](Point x,double){return 300+10*x[0];});
    std::cout<<report.json<<'\n';
    return report.l2<1.e-7 && frame.tangentError<1.e-7 ? 0 : 1;
}
