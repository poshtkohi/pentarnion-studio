#include "modules/symbolic_flint.hpp"

#include <nlohmann/json.hpp>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
using namespace penta::symbolic::core;
using Json=nlohmann::json;

void require(bool condition,const char* explanation) {
    if(!condition)throw std::runtime_error(explanation);
}

const auto dx=std::string("(1-x^2-y^2)*x-(2+x/3)*y+(z-x^2+y^2)/8");
const auto dy=std::string("(1-x^2-y^2)*y+(2+x/3)*x-(z-x^2+y^2)/8");
const Json field={dx,dy,"2*x*("+dx+")-2*y*("+dy+")-3*(z-x^2+y^2)"};

Json prove(ScalarContext& context,const Json& entries,Json options=Json::object()) {
    Json request={{"variables",{"x","y","z"}},{"entries",entries},{"graph",{"x^2-y^2"}}};
    request.update(options);
    return executeFlint(context,request,"certify_periodic_curve").value();
}

void nonplanarAttractor() {
    ScalarContext context;
    const auto proof=prove(context,field);
    require(proof.at("orbit_exists")==1&&proof.at("invariance_verified")==1&&
        proof.at("nonplanar_proved")==1&&proof.at("ambient_dimension")==3,
        "The nonplanar orbit graph was not certified in the full ambient field.");
    require(proof.at("direction")=="ccw"&&proof.at("transverse_certified")==1&&
        proof.at("stability")=="hyperbolic_attractor",
        "The coupled transverse dynamics were not verified.");
    const auto exact=6*std::numbers::pi_v<long double>/std::sqrt(35.L);
    const auto lo=proof.at("period_lower").get<long double>(),hi=proof.at("period_upper").get<long double>();
    require(proof.at("has_binary64_period")==1&&proof.at("period_bounds").size()==2&&lo<=exact&&exact<=hi&&hi-lo<.5L,
        "The period enclosure missed the independently known period.");
    require(proof.at("proof").contains("transverse_log_norm_margin"),"The transverse proof has no certified margin.");

    Json reversed=Json::array();
    for(const auto& component:field)reversed.push_back("-("+component.get<std::string>()+")");
    ScalarContext reverse;
    const auto repeller=prove(reverse,reversed,{{"time_direction","backward"}});
    require(repeller.at("direction")=="cw"&&repeller.at("stability")=="hyperbolic_repeller",
        "The reversed normal variational system did not verify the repeller.");
}

void translatedFourDimensionalCurve() {
    const std::string c="((x-1)/2)",s="((y+2)/2)";
    const Json exactField={"-(y+2)","x-1",c+"^2-"+s+"^2-(z-"+c+"*"+s+")",
        "-3*"+c+"^2*"+s+"-(w-"+c+"^3)"};
    ScalarContext context;
    const auto proof=prove(context,exactField,{{"variables",{"x","y","z","w"}},
        {"graph",{"x*y","x^3"}},{"center",{"1","-2"}},{"radius","2"}});
    require(proof.at("ambient_dimension")==4&&proof.at("nonplanar_proved")==1&&proof.at("orbit_exists")==1,
        "The translated and scaled four-dimensional embedding did not verify.");
    require(proof.at("period_lower").get<long double>()<=2*std::numbers::pi_v<long double>&&
        proof.at("period_upper").get<long double>()>=2*std::numbers::pi_v<long double>&&
        proof.at("transverse_certified")==0,"Neutral radial variation should leave hyperbolicity unproved.");
}

void inconclusiveAndInvalidCases() {
    ScalarContext wrong;
    const auto disagreement=prove(wrong,{"-y","x","0"});
    require(disagreement.at("outcome")=="invariance_disproved"&&disagreement.at("orbit_exists")==0&&
        disagreement.at("normal_residuals").at(1)!="0","Ambient failure to follow the proposed graph was missed.");

    ScalarContext stationary;
    const auto stalled=prove(stationary,{"0","0","0"});
    require(stalled.at("invariance_verified")==1&&stalled.at("outcome")=="angular_sign_unresolved"&&
        stalled.at("orbit_exists")==0,"A circle of equilibria is not a periodic orbit.");

    ScalarContext singular;
    auto withPole=field;
    withPole[0]="(x/x)*("+dx+")";
    const auto excluded=prove(singular,withPole,{{"max_depth",10}});
    require(excluded.at("outcome")=="source_guard_unresolved"&&excluded.at("orbit_exists")==0,
        "An original pole on the prescribed curve was hidden by cancellation.");

    ScalarContext budget;
    const auto limited=prove(budget,field,{{"max_cells",1}});
    require(limited.at("outcome")=="cell_budget"&&limited.at("orbit_exists")==0&&limited.at("visited_cells")==1,
        "The curve cover ignored its cell quota.");

    bool guarded=false;
    ScalarContext invalidGraph;
    try {(void)prove(invalidGraph,field,{{"graph",{"z+x"}}});}
    catch(const Error& error){guarded=error.status==1;}
    require(guarded,"The graph may only use the first two circle coordinate names.");

    bool cancelled=false;
    ScalarContext stopped(false,[](std::size_t){throw Error(6,"cancelled");});
    try {(void)prove(stopped,field);}
    catch(const Error& error){cancelled=error.status==6;}
    require(cancelled,"Embedded-orbit validation ignored cancellation.");
}
} // namespace

int main() {
    try {
        nonplanarAttractor();
        translatedFourDimensionalCurve();
        inconclusiveAndInvalidCases();
        std::cout<<"Certified embedded periodic curve tests passed.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
