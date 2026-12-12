#include "symbolic_charts.hpp"

#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using Json=nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeCharts;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

Json run(const Json& request) {
    ScalarContext context;
    return executeCharts(context,request).value();
}

void exact(const Json& written,const std::vector<std::string>& expected) {
    check(written.size()==expected.size(),"Unexpected compactification width.");
    ScalarContext context;
    for(std::size_t i=0;i<expected.size();++i) {
        const auto source=written.at(i).get<std::string>();
        if(context.zero(context.sub(context.parse(source),context.parse(expected[i])))!="proved")
            throw std::runtime_error("Exact compactification expression mismatch: "+source+" versus "+expected[i]);
    }
}

Json request(Json rhs) {
    return {{"op","compactify_directional"},{"entries",std::move(rhs)},
            {"variables",{"x","y","z","v","t","tau"}},{"axis",1},{"direction",1}};
}

void chartAndOverlap() {
    auto source=request({"x^2","x*y"});
    source["rhs"]={"2","6"};
    source["overlap_axis"]=2;
    source["overlap_direction"]=1;
    const auto result=run(source);
    check(result.at("evidence")=="exact_identity_checked"&&result.at("chart").at("clock_power")==1,
          "The quadratic two-dimensional chart requires a positive first-order clock.");
    exact(result.at("entries"),{"-z","0","z"});
    exact(result.at("boundary_rhs"),{"0","0","0"});
    exact(result.at("chart").at("forward"),{"1/z","v/z"});
    exact(result.at("chart").at("inverse"),{"1/x","y/x"});
    exact(result.at("time_reconstruction").at("initial_chart_state"),{"1/2","3"});
    check(result.at("time_reconstruction").at("outcome")=="finite_physical_time"&&
          result.at("time_reconstruction").at("elapsed")=="(1/2)","Wrong exact outgoing time on a non-coordinate ray.");
    check(result.at("states")==Json::array({"z","v","t"})&&result.at("time")=="tau",
          "The physical time state or chart clock identity was lost.");
    check(result.at("conditions").at(0).at("relation")=="nonnegative"&&
          result.at("physical_conditions").at(0).at("relation")=="positive",
          "Finite physical states and the regular compactification boundary were conflated.");
    const auto& overlap=result.at("overlap");
    exact(overlap.at("source_to_target"),{"z/v","1/v"});
    exact(overlap.at("vector_field_residuals"),{"0","0"});
    exact(Json::array({overlap.at("d_target_time_d_source_time")}),{"v"});

    source["entries"]={"x^2+x*y","x*y+x"};
    const auto mixed=run(source);
    exact(mixed.at("entries"),{"-z*(1+v)","z-v^2","z"});
    exact(mixed.at("boundary_rhs"),{"0","-v^2","0"});
    exact(mixed.at("overlap").at("vector_field_residuals"),{"0","0"});
    check(mixed.at("time_reconstruction").at("outcome")=="clock_ode_only",
          "An unproved escaping trajectory was labeled a monomial escape.");
}

void otherDirectionsAndDegrees() {
    auto source=request({"x*y","y^3"});
    source["axis"]=2;
    source["direction"]=-1;
    source["rhs"]={"0","-2"};
    const auto cubic=run(source);
    exact(cubic.at("entries"),{"-z","-v*z-v","z^2"});
    exact(cubic.at("chart").at("forward"),{"v/z","-1/z"});
    exact(Json::array({cubic.at("time_reconstruction").at("elapsed")}),{"1/8"});

    source=request({"x","y"});
    source["rhs"]={"2","3"};
    const auto linear=run(source);
    check(linear.at("time_reconstruction").at("outcome")=="infinite_physical_time",
          "Linear physical escape should require unbounded physical time.");
    exact(linear.at("entries"),{"-z","0","1"});

    const auto three=run({{"op","compactify_directional"},{"entries",{"x*y","y^2","y*w"}},
        {"variables",{"x","y","w","z","a","b","t","tau"}},{"axis",2},{"direction",1},
        {"rhs",{"4","2","10"}},{"overlap_axis",3},{"overlap_direction",1}});
    exact(three.at("entries"),{"-z","0","0","z"});
    exact(three.at("time_reconstruction").at("initial_chart_state"),{"1/2","2","5"});
    exact(three.at("overlap").at("vector_field_residuals"),{"0","0","0"});
}

void rejectedInputsAndConditions() {
    const auto rejected=[](const Json& input,int status) {
        try { run(input); }
        catch(const Error& failure) { return failure.status==status; }
        return false;
    };
    auto source=request({"x*t","y"});
    check(rejected(source,1),"An explicitly time-dependent vector field was accepted.");
    source=request({"x^17","y"});
    check(rejected(source,7),"A field outside the declared degree bound was accepted.");
    source=request({"x^2","x*y"});
    source["rhs"]={"-2","3"};
    check(rejected(source,1),"An initial point outside the selected finite chart was accepted.");
    source["rhs"]={"2","3"};
    source["entries"]={"x^2*(x-1)/(x-1)","x*y"};
    const auto guarded=run(source);
    check(guarded.at("physical_conditions").size()==2&&
          guarded.at("time_reconstruction").at("outcome")=="clock_ode_only",
          "A cancelled denominator lost its physical-domain guard or was used in an unrestricted travel-time proof.");
}
}

int main() {
    try {
        chartAndOverlap();
        otherDirectionsAndDegrees();
        rejectedInputsAndConditions();
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
