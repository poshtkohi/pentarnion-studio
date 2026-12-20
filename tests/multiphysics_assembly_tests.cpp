#include "penta/assembly.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Symbols=std::vector<std::string>;
using State=std::array<Sample,3>;
int checks=0;
void check(bool ok,const char* note) {
    if (!ok) throw std::runtime_error(note);
    ++checks;
}
void near(double a,double b,double tol=1.e-13) {
    if (!(std::abs(a-b)<=tol*(1+std::abs(b))))
        throw std::runtime_error("Unexpected result "+std::to_string(a)+" vs "+std::to_string(b));
    ++checks;
}
template<class Error=std::invalid_argument>
void rejects(const auto& op) {
    try { op(); }
    catch (const Error& err) {
        check(*err.what()!='\0',"Empty assembly diagnostic.");
        return;
    }
    throw std::runtime_error("Invalid assembly input accepted.");
}

void localLaws() {
    Symbols coordinates;
    std::vector<Parameter> params;
    for (int i=0;i<16;++i) coordinates.push_back("u"+std::to_string(i));
    for (int i=0;i<96;++i) params.push_back({"k"+std::to_string(i),double(i),"1"});
    std::array<Sample,16> full{},partials{};
    full[15].value=2;
    const SpatialLaw many("k95*u15",3,coordinates,params);
    near(many.evaluate({},0,full,partials),190);
    near(partials[15].value,95);
    rejects([&]{SpatialLaw("k95*u15_z",3,coordinates,params);});
    const Symbols names{"U","V","Z"};
    const SpatialLaw term("x+2*y+t+rate*U+V_y^2",2,names,{{"rate",3.5,"km/s"}},1.e-3);
    const auto inputs=term.inputs();
    check(inputs.size()==2 && inputs[0]==0 && inputs[1]==1,"Missed a gradient-only dependency.");
    const Point point{3,1,7};
    State state{},jac{};
    state[0].value=1.5;
    state[1].gradient={1,2,3};
    jac[2].gradient={1,2,3};
    near(term.evaluate(point,4,state,jac),5.263);
    near(term.evaluate(point,4,state),5.263);
    near(jac[0].value,3.5); near(jac[1].value,0); near(jac[1].gradient[1],0.004);
    near(jac[1].gradient[0],0); near(jac[1].gradient[2],0);
    near(jac[2].gradient[2],0);
    const SpatialLaw scalar("sqrt(x)+V*U",3,names,{},2,false);
    state[1].value=3;
    near(scalar.evaluate({},0,state,jac),9);  // x is passive, even at zero.
    near(jac[0].value,6); near(jac[1].value,3); near(jac[1].gradient[1],0);
    near(SpatialLaw(7).evaluate({},0,state,jac),7);
    near(jac[1].value,0); near(jac[0].value,0);
    check(SpatialLaw(7).inputs().empty(),"Constant law has dependencies.");
    rejects([&]{SpatialLaw("U",1,names);});
    rejects([&]{SpatialLaw("U_z",2,names);});
    rejects([&]{SpatialLaw("V_x",3,names,{},1,false);});
    rejects([&]{SpatialLaw("x",3,{"U","U_y"});});
    rejects([&]{SpatialLaw("x",3,names,{{"U",1,"1"}});});
    rejects([&]{(void)term.evaluate({},0,{});});
    rejects([&]{(void)term.evaluate({},0,state,std::span<Sample>(jac).first(2));});
    rejects<std::domain_error>([&]{(void)scalar.evaluate({-1,0,0},0,state);});
    rejects<std::domain_error>([]{SpatialLaw(std::numeric_limits<double>::infinity());});
}

// Evaluate the full flux and Joule source at one point. The conducting
// field deliberately occupies the middle coordinate in the state.
void comparePartials() {
    const Symbols fields{"T","V","a"};
    const auto law=[&](const char* formula){return SpatialLaw(formula,3,fields);};
    const ConstitutiveLaw terms{
        law("2+0.3*T+0.1*exp(V)+0.05*a_z^2+0.2*V_y"),
        law("T*(V_x+V_y+V_z)+V*sin(T_y)+a*V+T_z*a_x+t+z"),
        {law("0.2*V*T_y+V_z^2"),law("T_x*a_y+V_y*T"),law("a_z*V_x+a*T+exp(V_z)")},true};
    const Point p{1,2,0.1};
    const State reference{{{1.3,{0.3,-0.9,0.65}},{0.2,{-0.6,0.55,1.1}},{-0.8,{-2,0.7,0.95}}}};
    const auto eval=[&](const State& s,bool derivatives) {
        ElementResponse r;
        evaluateLaw(terms,3,1,p,0.75,s,derivatives,true,r);
        return r;
    };
    const auto r=eval(reference,true);
    const auto& g=reference[1].gradient;
    const double D=2+0.3*1.3+0.1*std::exp(0.2)+0.05*0.95*0.95+0.2*0.55;
    near(r.flux[0],-D*g[0]+0.2*0.2*(-0.9)+1.1*1.1);
    near(r.flux[1],-D*g[1]+0.3*0.7+0.55*1.3);
    near(r.flux[2],-D*g[2]+0.95*(-0.6)-0.8*1.3+std::exp(1.1));
    near(r.power,-(g[0]*r.flux[0]+g[1]*r.flux[1]+g[2]*r.flux[2]));
    near(r.source,1.3*(-0.6+0.55+1.1)+0.2*std::sin(-0.9)-0.8*0.2-0.65*2+0.75+0.1);
    for (std::size_t j=0;j<reference.size();++j) for (int b=-1;b<3;++b) {
        const auto& block=r.jac[j];
        const auto& dp=r.powerJac[j];
        auto perturb=[&](double h) {
            auto s=reference;
            if (b<0) s[j].value+=h;
            else s[j].gradient[b]+=h;
            return eval(s,false);
        };
        const double h=1.e-5;
        const auto plus=perturb(h),minus=perturb(-h);
        const auto compare=[&](double a,double hi,double lo){near(a,(hi-lo)/(2*h),2.e-8);};
        compare(b<0?block.sourceValue:block.sourceGradient[b],plus.source,minus.source);
        compare(b<0?dp.value:dp.gradient[b],plus.power,minus.power);
        for (int a=0;a<3;++a)
            compare(b<0?block.fluxValue[a]:block.fluxGradient[3*a+b],plus.flux[a],minus.flux[a]);
    }
    auto reused=r;
    evaluateLaw(terms,3,1,p,0.75,reference,false,false,reused);
    near(reused.power,0); near(reused.powerJac[0].value,0); near(reused.jac[1].fluxGradient[0],0);
    near(reused.flux[2],r.flux[2]); near(reused.source,r.source);
    ConstitutiveLaw constant;
    constant.diffusion=SpatialLaw(2);
    evaluateLaw(constant,2,1,p,0,reference,true,true,reused);
    near(reused.power,2*(g[0]*g[0]+g[1]*g[1]));
    near(reused.powerJac[1].gradient[0],4*g[0]);
    near(reused.powerJac[1].gradient[1],4*g[1]);
    near(reused.powerJac[1].gradient[2],0);
    near(reused.flux[2],0);
    rejects([&]{evaluateLaw(terms,1,1,p,0,reference,true,true,reused);});
    rejects([&]{evaluateLaw(terms,3,3,p,0,reference,true,true,reused);});
    rejects([&]{evaluateLaw(terms,3,0,p,0,std::array<Sample,17>{},true,true,reused);});
    constant.diffusion=SpatialLaw(-1);
    rejects<std::domain_error>([&]{evaluateLaw(constant,3,1,p,0,reference,true,true,reused);});
    constant.diffusion=SpatialLaw(0);
    constant.positiveDiffusion=true;
    rejects<std::domain_error>([&]{evaluateLaw(constant,3,1,p,0,reference,true,true,reused);});
    // The current and power themselves can be finite while a single
    // material derivative overflows. A residual-only call remains valid.
    State extreme{};
    extreme[1].value=1;
    extreme[1].gradient[0]=2;
    for (const auto* d : {"1+1e308*(V-1)", "1+1e308*V_y", "1+5e307*(V-1)", "1+5e307*V_y"}) {
        constant.diffusion=law(d);
        evaluateLaw(constant,3,1,p,0,extreme,false,true,reused);
        near(reused.power,4);
        rejects<std::domain_error>([&]{evaluateLaw(constant,3,1,p,0,extreme,true,true,reused);});
    }
}

Field quaternion(std::string name,std::string selection) {
    Field f;
    f.name=std::move(name);
    f.selection=std::move(selection);
    f.physics="equation"; f.unit="1"; f.sourceUnit="1/s";
    f.width=4; f.type=FieldType::Algebra; f.algebra="H";
    f.initial={1,2,3,4}; f.capacity={{2,4,6,8},"1"};
    return f;
}
Component layers() {
    Component c;
    c.name="layers";
    Field scalar;
    scalar.name="a"; scalar.unit="K"; scalar.physics="heat";
    c.fields={quaternion("u","left"),scalar,quaternion("v","right")};
    Condition bc;
    bc.field="u"; bc.selection="side"; bc.type="robin";
    bc.value={{10,20,30,40},"1"}; bc.coefficient={{0.25},"m/s"};
    c.conditions.push_back(bc);
    c.equations={{"u","",0,"3","",{}},{"u","",2,"","u_3+u_4_y",{}}};
    c.transfers={{"joint","u","v","0.1*(u_4-v_4)","m/s",4}};
    c.materials={{"material","right",{{"v_source",{{-1,-2,-3,-4},"1/s"}},
        {"v_capacity",{{10},"1"}},{"v_2_diffusion",{{0.3},"m^2/s"}},{"other",{{50},"1"}}}}};
    return c;
}
void coordinates() {
    const auto c=layers();
    const SystemStudy request{"layers",{"v","a","u"},{},{}};
    const auto model=expandCoordinates(c,request);
    const auto& flat=model.component;
    check(model.study.fields==Symbols{"v_1","v_2","v_3","v_4","a","u_1","u_2","u_3","u_4"},
          "Study order changed.");
    check(flat.fields.size()==9 && flat.fields[4].name=="a","Unexpected expanded field layout.");
    for (std::size_t k=0;k<4;++k) {
        auto suffix=std::to_string(k+1);
        const auto& u=flat.fields[k];
        check(u.name=="u_"+suffix && u.type==FieldType::Real && u.width==1 && u.algebra.empty() &&
              u.selection=="left","Expanded coordinate lost its shape or support.");
        check(u.initial==std::vector<double>{double(k+1)} &&
              u.capacity.values==std::vector<double>{2*double(k+1)},"Initial condition or mass.");
        const auto& b=flat.conditions.at(k);
        check(b.field==u.name && b.value.values==std::vector<double>{10*double(k+1)} &&
              b.coefficient.values==std::vector<double>{0.25},"Boundary coordinate data.");
        const auto& props=flat.materials.front().properties;
        check(props.at(k).name=="v_"+suffix+"_source" && props.at(k).data.values==std::vector<double>{-double(k+1)},
              "Coordinate material property.");
        check(props.at(k+4).name=="v_"+suffix+"_capacity" && props.at(k+4).data.values==std::vector<double>{10},
              "Shared material property.");
        check(flat.equations.at(k).field=="u_"+suffix && flat.equations.at(k).diffusion=="3",
              "Shared equation terms.");
    }
    check(flat.materials[0].properties.at(8).name=="v_2_diffusion" &&
          flat.materials[0].properties.at(9).name=="other","Explicit and unrelated properties.");
    const auto& tr=flat.transfers.at(0);
    check(tr.from=="u_4" && tr.to=="v_4" && tr.rate==c.transfers[0].rate && !tr.coordinate,
          "Coordinate transfer was remapped incorrectly.");
    check(flat.equations.size()==5 && flat.equations[4].field=="u_2" &&
          flat.equations[4].source=="u_3+u_4_y","Explicit coordinate equation.");
    check(c.fields.front().width==4 && c.fields.front().algebra=="H" && c.transfers.front().coordinate==4,
          "Expansion must leave input data unchanged.");
    // A degenerate width-one block keeps its name and nodal data.
    for (auto kind:{FieldType::Vector,FieldType::Tensor,FieldType::Algebra}) {
        auto one=c;
        auto& f=one.fields.at(1);
        f.type=kind;
        if (kind==FieldType::Algebra) f.algebra="R";
        f.initial={2,3};
        auto unfolded=expandCoordinates(one,request);
        const auto& field=unfolded.component.fields.at(4);
        check(field.name=="a" && field.width==1 && field.type==FieldType::Real &&
              field.algebra.empty() && field.initial==f.initial,"Width-one field expansion.");
    }
    const auto bad=[&](const auto& change) {
        auto copy=c;
        change(copy);
        rejects([&]{(void)expandCoordinates(copy,request);});
    };
    bad([](auto& v){v.fields[0].algebra.clear();});
    bad([](auto& v){v.fields[0].width=0;});
    bad([](auto& v){v.fields[0].width=17;});
    bad([](auto& v){v.fields[0].initial.pop_back();});
    bad([](auto& v){v.fields[0].capacity.values.pop_back();});
    bad([](auto& v){v.fields[1].type=FieldType::Complex;});
    bad([](auto& v){v.fields[1].type=FieldType::Tensor; v.fields[1].width=3;});
    bad([](auto& v){v.fields.push_back(v.fields.front());});
    bad([](auto& v){auto f=v.fields[1]; f.name="v_3"; v.fields.push_back(f);});
    bad([](auto& v){v.conditions[0].value.values.pop_back();});
    bad([](auto& v){v.equations[0].coordinate=5;});
    bad([](auto& v){v.materials[0].properties[0].data.values.pop_back();});
    bad([](auto& v){v.fields[2].algebra="DifferentBasis";});
    bad([](auto& v){v.fields[2].algebra.clear(); v.fields[2].type=FieldType::Vector;});
    bad([](auto& v){v.transfers[0].coordinate=0;});
    bad([](auto& v){v.transfers[0].coordinate=5;});
    bad([](auto& v){v.transfers[0].to="a";});
    bad([](auto& v){v.kinetics.push_back({"u","u_1",false});});
    bad([](auto& v){v.reactions.push_back({{"u","v"},{-1,1},"u_3","1/s"});});
    for (const auto& fields:{Symbols{"u"},Symbols{"u","u","v"},Symbols{"missing"}}) {
        auto badStudy=request;
        badStudy.fields=fields;
        rejects([&]{(void)expandCoordinates(c,badStudy);});
    }
}
} // namespace

int main() {
    try {
        localLaws();
        comparePartials();
        coordinates();
        std::cout << checks << " unified assembly checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
