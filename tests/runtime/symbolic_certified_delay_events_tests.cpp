#include "symbolic_polynomials.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>

#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executePolynomials;
using Json=nlohmann::json;
using Rational=boost::multiprecision::cpp_rational;

void require(bool valid,const char* diagnostic) {
    if(!valid)throw std::runtime_error(diagnostic);
}

Json analyze(Json lags,Json sources,std::string lower="0",std::string upper="1/2",unsigned bits=32) {
    ScalarContext context;
    const auto response=executePolynomials(context,{{"variables",{"t"}},{"entries",std::move(lags)},
        {"lower",std::move(lower)},{"upper",std::move(upper)},{"sources",std::move(sources)},{"bits",bits}},
        "certified_delay_events");
    require(response.has_value(),"The certified delay event operation is unavailable.");
    return *response;
}

void closedIntervalAndMixedMultiplicity() {
    const auto report=analyze({"t+2+t*(t-1/3)^2*(t-1/2)","t+2","t+2+(t^2-1/8)"},{"-2","-4"});
    const auto& events=report.at("events");
    const auto& rows=report.at("entries");
    require(report.at("verification")=="positivity_and_exact_sturm_counts_verified"&&
        report.at("event_count")==4&&report.at("continuous_contact_count")==1&&
        report.at("ordering_groups")==4&&rows.size()==32&&report.at("pairs").size()==6,
        "Failed complete coverage of mixed isolated and continuous event pairs.");
    require(events.at(0).at("lower")=="0"&&events.at(0).at("upper")=="0"&&
        rows.at(5)=="0"&&rows.at(6)=="1"&&events.at(3).at("lower")=="1/2"&&
        events.at(3).at("upper")=="1/2"&&rows.at(29)=="1"&&rows.at(30)=="0",
        "Closed endpoints lost exact ownership or their one-sided orientation.");
    require(events.at(1).at("multiplicity")==2&&events.at(1).at("kind")=="grazing"&&
        rows.at(13)=="1"&&rows.at(14)=="1"&&events.at(2).at("multiplicity")==1,
        "Mixed multiplicities or orientations are incorrect.");
    const Rational low(events.at(2).at("lower").get<std::string>());
    const Rational high(events.at(2).at("upper").get<std::string>());
    require(low*low<Rational(1)/8&&high*high>Rational(1)/8&&
        high-low<=Rational(1)/(boost::multiprecision::cpp_int(1)<<32),
        "Irrational crossing bounds do not isolate the positive root with the requested width.");
}

void groupingAndGuards() {
    const Json lagMaps={"t+1+(t-1/3)^2","t+1+(t-17/52)^2"};
    const auto coarse=analyze(lagMaps,{"-1"},"0","1/2",1);
    require(coarse.at("event_count")==2&&coarse.at("ordering_groups")==1&&coarse.at("overlap_groups")==1,
        "Overlapping enclosures incorrectly claim an order.");
    const auto fine=analyze(lagMaps,{"-1"});
    require(fine.at("ordering_groups")==2&&fine.at("overlap_groups")==0&&
        fine.at("events").at(0).at("lag")==2&&fine.at("events").at(1).at("lag")==1,
        "Disjoint rational enclosures did not recover the correct order.");
    const auto invalid=analyze({"1","(t-1/7)^2"},{"-1"});
    require(invalid.at("invalid_lag_count")==1&&invalid.at("execution")=="partial"&&
        invalid.at("lags").at(1).at("strictly_positive")==false&&!invalid.contains("entries"),
        "A lag with an interior tangency at zero must fail the strict positivity check.");
    const auto none=analyze({"t+2"},{"-1"});
    require(none.at("event_count")==0&&none.at("continuous_contact_count")==0&&none.at("entries").empty(),
        "An exact empty event set needs a successful empty certificate.");
    bool rejected=false;
    try {(void)analyze({"t/t+1"},{"-1"},"-1","1");}
    catch(const Error& failure){rejected=failure.status==1;}
    require(rejected,"A removable source pole must not be silently admitted as an unconditional lag.");
}
void polynomialWitness() {
    const std::string q="(t-(t^2+3/16+(x-1-t)/5))";
    const std::string past="(1+"+q+"+"+q+"^2)";
    const std::string future="(1+"+q+")";
    const auto run=[](const Json& request) {
        ScalarContext context;
        const auto result=executePolynomials(context,request,"certified_polynomial_delay_events");
        require(result.has_value(),"The polynomial delay witness operation is unavailable.");
        return *result;
    };
    Json input={{"variables",{"x","y"}},{"delayed",{"z","w"}},{"time","t"},
        {"entries",{"1+(z-"+past+")*(z-"+future+")+w-2*"+q,"2+y-2*t"}},
        {"history",{"1+t+t^2","2*t"}},{"continuation",{"1+t","2*t"}},
        {"lag","t^2+3/16+(x-1-t)/5"},{"history_lower","-1/4"},
        {"upper","1"},{"sources",{"0","1/32","1/16"}},{"bits",28}};
    const auto success=run(input);
    require(success.at("witness_verified")==1&&success.at("prescribed_history_used")==1&&
        success.at("continuation_used")==1&&success.at("event_count")==5&&
        success.at("verification")=="trajectory_identity_and_exact_sturm_counts_verified",
        "A genuinely delayed, two-state piecewise polynomial witness was not verified.");
    require(success.at("events").at(2).at("multiplicity")==2&&success.at("events").at(2).at("kind")=="grazing",
        "Root isolation after the history junction lost a grazing event.");

    const auto original=input;
    input["entries"][0]="1+z-"+past;
    require(run(input).at("verification")=="continuation_residual_failed",
        "An identity valid only before the junction was incorrectly certified beyond it.");
    input["upper"]="1/4";  // q is zero at the upper endpoint, but never positive.
    input["sources"]={"0"};
    const auto endpoint=run(input);
    require(endpoint.at("witness_verified")==1&&endpoint.at("continuation_used")==0&&endpoint.at("event_count")==1&&
        endpoint.at("events").at(0).at("lower")=="1/4",
        "The endpoint junction was incorrectly treated as an open continuation branch.");
    input=original;
    input["history_lower"]="-1/8";
    require(run(input).at("verification")=="history_domain_failed",
        "A witness using times earlier than the supplied past was certified.");
    input["history_lower"]="-3/16";
    require(run(input).at("witness_verified")==1,
        "Equality at valid history-domain endpoints was incorrectly rejected.");
    input=original;
    input["lag"]="(t-1/2)^2";
    require(run(input).at("verification")=="strict_lag_positivity_failed",
        "An interior touch of zero lag was incorrectly certified.");
    input=original;
    input["continuation"][0]="2+t";
    require(run(input).at("verification")=="history_junction_mismatch",
        "A discontinuity at the history junction was incorrectly certified.");
    input=original;
    input["history"][0]="1+t+t^2+t/t-1";
    bool rejected=false;
    try {(void)run(input);}
    catch(const Error& error){rejected=error.status==1;}
    require(rejected,"A history with a domain condition was incorrectly certified.");
}

void jointNeutralWitness() {
    const auto run=[](const Json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"certified_polynomial_delay_events").value();
    };
    const std::string a="(-(t-1)^2)",b="(t-1/2)";
    const std::string full="1+z-"+a+"-"+a+"^2+(v-1)*(w-"+b+"-(v-1)^2/4)+(u-1)*(z-"+a+"-(u-1)^2/4)";
    Json input={{"variables",{"x"}},{"delayed",{"z","w"}},{"delayed_derivatives",{"u","v"}},
        {"time","t"},{"entries",{full}},{"history",{"t+t^2"}},{"continuation",{"t"}},
        {"lag",{"t+(t-1)^2","1/2"}},{"history_lower","-1"},{"upper","2"},{"sources",{"0"}}};
    const auto result=run(input);
    require(result["witness_verified"]==1&&result["neutral_witness"]==1&&result["lag_count"]==2&&
        result["branch_pattern_count"]==2&&result["event_count"]==2&&
        result["events"][0]["kind"]=="crossing"&&result["events"][1]["kind"]=="grazing",
        "Joint neutral witnesses must prove the reachable history patterns and grazing contact.");
    input["history"][0]="2*t+t^2";
    require(run(input)["verification"]=="history_derivative_junction_mismatch",
        "Neutral witnesses must reject a discontinuous history derivative.");
    input["history"][0]="t+t^2";
    input["entries"][0]=full+"+w-"+b+"-"+b+"^2";
    const auto rejected=run(input);
    require(rejected["verification"]=="joint_branch_residual_failed"&&
        rejected["failed_branches"]==Json({"prescribed_history","continuation"}),
        "A residual in an actual mixed branch must not be ignored.");
}

} // namespace

int main() {
    try {
        closedIntervalAndMixedMultiplicity();
        groupingAndGuards();
        polynomialWitness();
        jointNeutralWitness();
        std::cout<<"Verified certified delay event coverage, multiplicities and enclosures.\n";
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
