#include "symbolic_core.hpp"

#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using Json=nlohmann::json;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::Error;

void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

Json problem(const char* rhs,const char* method="pece") {
    return {{"abi","penta_mp_caputo_v1"},{"digits",50},{"method",method},{"states",{"x"}},
            {"time","t"},{"entries",{rhs}},{"initial",{"5/7"}},{"parameters",Json::object()},
            {"alpha","1/2"},{"t0","7/5"},{"t1","12/5"},{"output_times",{"7/5","12/5"}},{"steps",16}};
}

void checkError(ScalarContext& c,const std::string& result,const std::string& reference,
                const std::string& tolerance,unsigned digits) {
    const auto difference=c.parse("abs(("+result+")-("+reference+"))");
    const auto measured=c.evaluatePoint({difference,c.parse(tolerance)},digits);
    require(c.comparePrecisionScalars(measured[0],measured[1])<0,"Reference error exceeds its test threshold.");
}

void analyticForcing() {
    for(const auto digits:{50u,100u}) {
        for(const auto* method:{"pece","pi_trapezoid"}) {
            ScalarContext c(false);
            auto options=problem("3+2*(t-7/5)",method);
            options["digits"]=digits;
            options["steps"]=7; // Exact non-dyadic uniform step.
            const auto result=c.integrateMpFractional(options);
            require(result.at("completed")==true,"Smooth manufactured forcing failed.");
            require(result.at("history_work").get<std::size_t>()>0,"History work was not accounted.");
            checkError(c,result.at("entries").back().get<std::string>(),"5/7+26/(3*sqrt(pi))",
                       "1e-"+std::to_string(digits-5),digits+5);
        }
    }
}

void extensionAndSampling() {
    ScalarContext c(false);
    auto options=problem("-x","pi_trapezoid");
    options["initial"]={"1"};
    options["t0"]="0";
    options["t1"]="1/2";
    options["output_times"]={"1/2"};
    options["steps"]=8;
    options["retain_checkpoint"]=true;
    const auto first=c.integrateMpFractional(options);
    require(first.at("checkpoint_status")=="available","Full MPFR memory checkpoint was not retained.");
    auto resumed=options;
    resumed["history"]=first.at("history");
    resumed["output_times"]={"1"};
    const auto extended=c.integrateMpFractional(resumed);
    auto full=options;
    full["t1"]="1";
    full["steps"]=16;
    full["output_times"]={"1/80","1/2","1"};
    const auto uninterrupted=c.integrateMpFractional(full);
    require(extended.at("completed")==true&&extended.at("accepted_steps")==16&&
            extended.at("entries").back()==uninterrupted.at("entries").back(),
            "Continuing the stored MPFR memory did not reproduce the uninterrupted trajectory.");
    require(uninterrupted.at("interpolated_samples")==1,"Off-grid sampling did not report linear interpolation.");
    try {
        resumed["digits"]=51;
        (void)c.integrateMpFractional(resumed);
        require(false,"Incompatible checkpoint precision was accepted.");
    } catch(const Error& error) {require(error.status==1,"Wrong checkpoint precision failure classification.");}
}

void dampedEndpoint() {
    ScalarContext context(false);
    auto options=problem("-sqrt(x)-(8/5)*(1-t)","pi_trapezoid");
    options["initial"]={"1"};
    options["t0"]="0";
    options["t1"]="1";
    options["output_times"]={"1"};
    options["steps"]=1;
    const auto result=context.integrateMpFractional(options);
    require(result.at("completed")==true,"Damped MPFR endpoint failed near the square-root boundary.");
    const auto reference="((sqrt((4/(3*sqrt(pi)))^2+4*(1-(13/10)*4/(3*sqrt(pi))))-4/(3*sqrt(pi)))/2)^2";
    ScalarContext independentReference(false);
    checkError(independentReference,result.at("entries").back().get<std::string>(),reference,"1e-42",55);
}

void convergenceAndOrder() {
    ScalarContext c(false);
    auto options=problem("-x","pi_trapezoid");
    options["initial"]={"1"};
    options["t0"]="0";
    options["t1"]="1";
    options["steps"]=64;
    options["output_times"]={"0","1"};
    options["refinement"]=2;
    const auto result=c.integrateMpFractional(options);
    require(result.at("completed")==true&&result.at("refinement_grids")==Json({64,128,256})&&
            result.at("refinement_status")=="completed"&&result.at("refinement_maxima").size()==2,
            "Three independent complete histories were not compared.");
    checkError(c,result.at("entries").at(1).get<std::string>(),
               "0.427583576155807004410750344490515180820159503164252663745539","0.002",55);

    auto unit=problem("1");
    unit["alpha"]="1";
    const auto ordinary=c.integrateMpFractional(unit);
    require(ordinary.at("backend")=="mpfr_ordinary_ode"&&ordinary.at("completed")==true&&
            ordinary.at("operator")=="ordinary_derivative","Exact unit order did not use the existing ODE path.");
    checkError(c,ordinary.at("entries").back().get<std::string>(),"12/7","1e-42",55);
    auto near=unit;
    near["alpha"]="1-1e-100";
    try {
        (void)c.integrateMpFractional(near);
        require(false,"A small nonunit order deficit was rounded to ordinary.");
    } catch(const Error& error) {require(error.status==1,"Wrong nonunit precision-limit status.");}
    near["digits"]=100;
    const auto nonunit=c.integrateMpFractional(near);
    require(nonunit.at("backend")=="mpfr"&&nonunit.at("completed")==true,"Representable nearby order did not take the fractional path.");
    near["digits"]=50;
    near["alpha"]="1e-120";
    require(c.integrateMpFractional(near).at("completed")==true,"Stable weights failed at very small positive order.");
}
}

int main() {
    try {
        analyticForcing();
        extensionAndSampling();
        dampedEndpoint();
        convergenceAndOrder();
        std::cout << "MPFR Caputo numerical oracles, precision and full-memory continuation passed.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
