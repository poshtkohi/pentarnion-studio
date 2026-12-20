#include "penta/equations.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void close(double actual,double expected,double tol=1e-8) {
    ++checks;
    if (!(std::abs(actual-expected)<=tol*(1+std::abs(expected))))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(actual));
}
template<class F> void reject(F fn,std::string_view why) {
    ++checks;
    try {fn();}
    catch (const std::exception& e) {
        if (std::string_view(e.what()).find(why)!=std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Expected diagnostic containing "+std::string(why));
}
Model sample() {
    Component c;
    c.name="strip";
    c.mesh={2, {{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}},
        {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
        {{{0,1},1},{{1,2},1},{{2,5},2},{{5,4},1},{{4,3},1},{{3,0},3}},
        {{{1,4},4}}};
    c.selections={{"all",Entity::Region,{1,2},{}},{"left",Entity::Boundary,{3},{}},{"right",Entity::Boundary,{2},{}}};
    c.materials={{"metal","all",{{"thermal_conductivity",{{2},"W/(m*K)"}},
        {"sigma0",{{3},"S/m"}},{"electrical_conductivity",{{},"mS/m"},"1000*sigma0/(1+0.01*(T-300))"}}}};
    c.fields={{"V","electric","V",FieldType::Real,1,"",Entity::Region,"",{}},{"T","heat","K",FieldType::Real,1,"",Entity::Region,"",{}}};
    c.fields[1].initial={300};
    c.conditions={{"V","left","fixed",{{3},"V"},{},{}},{"V","right","fixed",{{0},"V"},{},{}},
                  {"T","left","fixed",{{300},"K"},{},{}},{"T","right","fixed",{{300},"K"},{},{}}};
    c.couplings={{"joule_heating","V","T"},{"temperature_feedback","T","V"}};
    return {"test",{c}};
}
void derivatives() {
    SystemStudy study{"strip",{"V","T"},{},{}};
    auto model=sample();
    auto& c=model.components[0];
    c.equations={{"V","",0,"","T_x*V+V_y",{"0.2*V_y","T*0.01+x",""}},
                 {"T","",0,"1+V_x^2+T_y^2","V*T+sin(T_x)",{"V_x*T","V*T_y",""}}};
    const auto compiled=compileSystem(model,study);
    model={}; // no references to the input model may survive compilation
    std::vector<Sample> u={{2,{-2,1}},{300,{1,-1}}};
    auto eval=[&](const std::vector<Sample>& s) {
        std::vector<Response> r(2);
        compiled.law(0,{0.25,0.1},s,r);
        return r;
    };
    const auto result=eval(u);
    close(result[0].flux[0],6.2);
    close(result[0].flux[1],0.25);
    close(result[1].source,600+std::sin(1.)+12.4-0.25);
    // Independent centred differences check all 36 local Jacobian entries.
    for (Id j=0;j<2;++j) for (Id b=0;b<3;++b) {
        const double h=1e-5;
        auto up=u,down=u;
        (b?up[j].gradient[b-1]:up[j].value)+=h;
        (b?down[j].gradient[b-1]:down[j].value)-=h;
        auto hi=eval(up),lo=eval(down);
        for (Id i=0;i<2;++i) {
            const auto& p=result[i].jac[j];
            close(b?p.sourceGradient[b-1]:p.sourceValue,(hi[i].source-lo[i].source)/(2*h),1e-7);
            for (Id a=0;a<2;++a)
                close(b?p.fluxGradient[3*a+b-1]:p.fluxValue[a],(hi[i].flux[a]-lo[i].flux[a])/(2*h),1e-7);
        }
    }
    u[1].value=100;
    reject([&]{eval(u);},"positive");
}
void studyChecks() {
    SystemStudy study{"strip",{"V","T"},{},{}};
    auto model=sample();
    auto& c=model.components.front();
    const auto solution=solveCoupled(compileSystem(model,study));
    close(solution.integrals[1],3*(solution.fields[0].reactions[0]+solution.fields[0].reactions[3]));
    close(solution.fields[1].balance,0.);
    close(solution.fields[1].integratedSource,solution.integrals[1]);
    close(solution.fields[1].jouleBulk,solution.integrals[1]);
    close(solution.fields[1].jouleContact,0.);
    close(solution.fields[0].jouleBulk,0.);
    for (Id cell=0;cell<solution.sources[1].size();++cell)
        close(solution.fields[1].cellSource.at(cell),solution.sources[1][cell]);
    study.options.coupling=Coupling::OneWay;
    reject([&]{compileSystem(model,study);},"one_way");
    c.materials[0].properties.back().expression="3000";
    study.options.coupling=Coupling::FullyCoupled;
    reject([&]{compileSystem(model,study);},"temperature_feedback");
    c.couplings.pop_back();
    study.options.coupling=Coupling::OneWay;
    close(solveCoupled(compileSystem(model,study)).integrals[1],13.5);
    auto loaded=model;
    loaded.components[0].equations={{"T","",0,"","1"}};
    const auto additional=solveCoupled(compileSystem(loaded,study));
    close(additional.integrals[1],15.5);
    close(additional.fields[1].jouleBulk,13.5);
    std::swap(study.fields[0],study.fields[1]);
    reject([&]{compileSystem(model,study);},"donor");
    study.fields={"V"};
    close(solveCoupled(compileSystem(model,study)).fields[0].flux[0][0],4.5);
    study.fields={"T"};
    reject([&]{compileSystem(model,study);},"included");
    study.fields={"V","V"};
    reject([&]{compileSystem(model,study);},"Repeated");
    study.fields={"V","T"};
    c.couplings.push_back({"joule_heating","V","T"});
    reject([&]{compileSystem(model,study);},"Repeated");
    c.couplings.pop_back();
    c.equations={{"T","",0,"","z"}};
    reject([&]{compileSystem(model,study);},"Unknown symbol");
    c.equations[0].source="2";
    c.equations[0].flux[2]="1";
    reject([&]{compileSystem(model,study);},"3D");
    c.equations[0].flux[2]="";
    c.equations.push_back({"T","metal",0,"","x"});
    reject([&]{compileSystem(model,study);},"Overlapping");
    c.equations.clear();
    study.limits.maxBytes=100;
    reject([&]{compileSystem(model,study);},"memory");
}
void coordinates() {
    auto model=sample();
    auto& c=model.components[0];
    c.couplings.clear();
    c.fields={{"q","equation","1",FieldType::Algebra,4,"H",Entity::Region,"",{}}};
    c.fields[0].sourceUnit="1/s";
    c.conditions={{"q","left","fixed",{{1,2,3,4},"1"},{},{}}};
    c.equations={{"q","",0,"1",""},{"q","",2,"","q_1+q_3_x"}};
    SystemStudy study{"strip",{"q"},{},{}};
    auto problem=compileSystem(model,study);
    std::vector<Sample> state(4);
    state[0].value=1;
    state[2].gradient[0]=4;
    std::vector<Response> out(4);
    problem.law(1,{},state,out);
    close(out[1].source,5);
    close(out[1].jac[2].sourceGradient[0],1);
    close(out[0].source,0);
    c.equations[1].coordinate=5;
    reject([&]{compileSystem(model,study);},"coordinate");
}
}
int main() {
    try {
        derivatives();
        studyChecks();
        coordinates();
        std::cout<<checks<<" equation compiler checks passed\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
