#include "symbolic_polynomials.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>

#include <array>
#include <algorithm>
#include <cmath>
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

Rational number(const Json& input) {
    return Rational(input.get<std::string>());
}

Json solve(const Json& request,std::string_view operation="certify_neutral_delay") {
    ScalarContext context;
    const auto response=executePolynomials(context,request,operation);
    require(response.has_value(),"The rigorous neutral delay operation is unavailable.");
    return *response;
}

Json benchmark() {
    return {{"time","t"},{"variables",{"x"}},{"delayed",{"z","w"}},
        {"delayed_derivatives",{"r","s"}},
        {"entries",{"1+(r-1)^2/16+(s-1)^2/32+(z-w-1/4)^2/64"}},
        {"history",{"1+t"}},{"lag",{"1/4","1/2+(x-1-t)/16"}},
        {"history_lower","-3/4"},{"upper","3/4"},{"step","1/16"}};
}

void mixedLagsAndSolvedHistory() {
    const auto report=solve(benchmark());
    require(report.at("trajectory_complete")==1&&report.at("slab_count")==12&&
            report.at("lag_count")==2&&report.at("columns")==6&&report.at("proved_until")=="3/4",
        "The mixed nonlinear benchmark did not reach the final time.");
    const auto& rows=report.at("entries");
    const auto& proof=report.at("slabs");
    for(std::size_t row=0;row<12;++row) {
        const auto i=6*row;
        const auto a=number(rows.at(i)),b=number(rows.at(i+1));
        const auto& slab=proof.at(row);
        require(a==Rational(row)/16&&b==Rational(row+1)/16,
            "A neutral enclosure slab lost its exact time endpoints.");
        require(number(rows.at(i+2))<=1+a&&number(rows.at(i+3))>=1+b&&
                number(rows.at(i+4))<=1&&number(rows.at(i+5))>=1,
            "A certified slab failed to enclose the exact path or its slope.");
        const auto& end=slab.at("endpoint").at(0);
        require(number(end.at(0))<=1+b&&number(end.at(1))>=1+b&&
                number(end.at(1))-number(end.at(0))<Rational(1)/4,
            "The analytic endpoint was not covered by the enclosure.");
        const auto& delayed=slab.at("delayed_arguments");
        require(number(delayed.at(0).at(0))==a-Rational(1)/4&&
                number(delayed.at(0).at(1))==b-Rational(1)/4&&
                number(delayed.at(1).at(0))<=a-Rational(1)/2&&
                number(delayed.at(1).at(1))>=b-Rational(1)/2&&
                number(delayed.at(1).at(1))<=a,
            "The certificate lost causal coverage of a delayed argument.");
    }
}

void strictCausalityAndFinitePrefix() {
    Json input={{"time","t"},{"variables",{"x"}},{"delayed",{"z"}},
        {"delayed_derivatives",{"r"}},{"entries",{"1+(r-1)^2/32"}},
        {"history",{"1+t"}},{"lag",{"1/10"}},{"history_lower","-1/10"},
        {"upper","3/10"},{"step","2/5"}};
    const auto refined=solve(input);
    require(refined.at("trajectory_complete")==1&&refined.at("failed_attempts").get<int>()>0&&
            refined.at("slabs").at(0).at("delayed_arguments").at(0).at(0)=="-1/10",
        "Causality refinement lost an exact rational history endpoint.");
    input["lag"]={"1/2+2*t"};
    input["history_lower"]="-3/4";
    input["upper"]="1/2";
    input["step"]="1/8";
    const auto domain=solve(input);
    require(domain.at("trajectory_complete")==0&&domain.at("execution")=="partial"&&
            domain.at("verification")=="tube_inclusion_unresolved"&&domain.at("proved_until")=="1/4"&&
            domain.at("slab_count")==2,
        "The proof did not retain exactly the prefix with access to prescribed history.");
}

void rationalPiecesAndSparseCoordinates() {
    Json input={{"time","t"},{"variables",{"x","y","v"}},
        {"delayed",{"zx","zy","zv","wx","wy","wv"}},
        {"delayed_derivatives",{"rx","ry","rv","sx","sy","sv"}},
        {"entries",{"1+(rx-1)^2/64","-1+(sy+1)^2/64","2+(rv-2)^2/64"}},
        {"rhs_denominator",{"1","1","1+(zv-5/2-2*t)^2/64"}},
        {"history",{"(1+t)*(1+t^2)+(t+1/4)^2","1+t","2-t","2-t","3+2*t","3+2*t"}},
        {"history_denominator",{"1+t^2","1","1","1","1","1"}},
        {"history_knots",{"-1/4"}},{"lag",{"1/4","1/2+(x-1-t)^2/64"}},
        {"lag_denominator",{"1","1+(y-2+t)^2/64"}},
        {"history_lower","-3/4"},{"upper","3/4"},{"step","1/32"}};
    const auto certified=solve(input);
    require(certified.at("trajectory_complete")==1&&certified.at("history_piece_count")==2&&
            certified.at("state_count")==3&&certified.at("lag_count")==2,
        "A three-dimensional rational neutral system failed to reach the final time.");
    const auto& endpoint=certified.at("endpoint_bounds");
    const std::array<Rational,3> expected{Rational(7)/4,Rational(5)/4,Rational(9)/2};
    for(std::size_t i=0;i<expected.size();++i) {
        const auto low=number(endpoint[i][0]),high=number(endpoint[i][1]);
        if(low>expected[i]||expected[i]>high||high-low>=Rational(1)/16)
            throw std::runtime_error("Rational neutral endpoint "+std::to_string(i+1)+": ["+
                low.str()+", "+high.str()+"] does not tightly enclose "+expected[i].str()+".");
    }

    input["history"][0]="(1+t)*(t^2-1)+(t+1/4)^2";
    input["history_denominator"][0]="t^2-1";
    require(solve(input).at("trajectory_complete")==1,
        "A strictly negative history denominator was not certified.");
    input["history_denominator"][0]="t+1/2";
    const auto pole=solve(input);
    require(pole.at("verification")=="history_pole"&&pole.at("slab_count")==0,
        "A pole inside a prescribed history piece was accepted.");
    input["history_denominator"][0]="(t+1/2)^2";
    require(solve(input).at("verification")=="history_pole",
        "An even-multiplicity pole with matching endpoint signs was accepted.");
    input["history_denominator"][0]="1";
    input["history"][0]="5/4+2*t";
    require(solve(input).at("verification")=="history_piece_derivative_mismatch",
        "A history derivative jump was mistaken for a compatible classical history.");
    input["history"][0]="1+t";
    input["rhs_denominator"][0]="x-1";
    require(solve(input).at("verification")=="initial_field_pole",
        "An initial RHS pole was accepted.");
    input["rhs_denominator"][0]="1";
    input["lag_denominator"][0]="x-1";
    require(solve(input).at("verification")=="initial_lag_pole",
        "An initial lag pole was accepted.");
}

void denseDelayAndField() {
    const std::vector<std::string> now{"x1","x2","x3","x4","x5","x6","x7","x8"};
    const std::vector<std::string> delayed{"z1","z2","z3","z4","z5","z6","z7","z8"};
    const std::vector<std::string> slope{"r1","r2","r3","r4","r5","r6","r7","r8"};
    const std::vector<std::string> field{"1+((z1-t-3/4)^2+(z2-t-7/4)^2+(z3-t-11/4)^2+(z4-t-15/4)^2+(r1-1)^2+(r2-1)^2+(r3-1)^2+(r4-1)^2+(x1-1-t)^2)/512","1","1","1","1","1","1","1"};
    const std::vector<std::string> past{"1+t","2+t","3+t","4+t","5+t","6+t","7+t","8+t"};
    const auto lag="1/4+((x1-1-t)^2+(x2-2-t)^2+(x3-3-t)^2+(x4-4-t)^2+(x5-5-t)^2+(x6-6-t)^2+(x7-7-t)^2+(x8-8-t)^2)/256";
    const Json input={{"time","t"},{"variables",now},{"delayed",delayed},{"delayed_derivatives",slope},
        {"entries",field},{"history",past},{"lag",{lag}},{"lag_denominator",{"1+(x1-1-t)^2/128"}},
        {"history_lower","-1/2"},{"upper","1/2"},{"step","1/32"}};
    const auto report=solve(input);
    require(report.at("trajectory_complete")==1&&report.at("dense_expression_count")==2,
        "The dense field and clock-dependent eight-state lag did not finish the requested interval.");
    const auto& endpoints=report.at("endpoint_bounds");
    for(std::size_t i=0;i<now.size();++i) {
        const Rational exact=Rational(i+1)+Rational(1)/2;
        require(number(endpoints.at(i).at(0))<=exact&&number(endpoints.at(i).at(1))>=exact,
            "Dense neutral proof omitted the exact solution.");
    }

    auto pole=input;
    pole["rhs_denominator"]={"t+(z1-3/4)^2+(z2-7/4)^2+(z3-11/4)^2+(z4-15/4)^2+(r1-1)^2+(r2-1)^2+(r3-1)^2+(r4-1)^2",
                             "1","1","1","1","1","1","1"};
    const auto rejected=solve(pole);
    require(rejected.at("verification")=="initial_field_pole"&&rejected.at("slab_count")==0,
        "A pole in a dense field was accepted.");
}

void retainPrefixBeforePole() {
    const Json input={{"time","t"},{"variables",{"x"}},{"delayed",{"z"}},
        {"delayed_derivatives",{"r"}},{"entries",{"1"}},{"rhs_denominator",{"1-2*t"}},
        {"history",{"1+t"}},{"lag",{"1/4"}},{"history_lower","-1/4"},
        {"upper","1"},{"step","1/8"}};
    const auto report=solve(input);
    const auto last=number(report.at("proved_until"));
    require(report.at("trajectory_complete")==0&&last>0&&last<Rational(1)/2,
        "The rational neutral proof discarded its prefix or continued through an RHS pole.");
}

void twoCoordinateHistoryAndRejections() {
    Json input={{"time","t"},{"variables",{"x","y"}},{"delayed",{"z","w"}},
        {"delayed_derivatives",{"r","s"}},
        {"entries",{"1+(r-1)^2/32","-2+(s+2)^2/64+(w-(5/2-2*t))^2/64"}},
        {"history",{"1+t","2-2*t"}},{"lag",{"1/4"}},{"history_lower","-1/4"},
        {"upper","1/2"},{"step","1/16"}};
    const auto both=solve(input);
    const auto& bounds=both.at("endpoint_bounds");
    require(both.at("trajectory_complete")==1&&both.at("columns")==10&&
            number(bounds.at(0).at(0))<=Rational(3)/2&&number(bounds.at(0).at(1))>=Rational(3)/2&&
            number(bounds.at(1).at(0))<=1&&number(bounds.at(1).at(1))>=1,
        "The coordinate and delayed-slope ordering excluded an analytic two-state solution.");
    input["max_steps"]=2;
    const auto limited=solve(input);
    require(limited.at("trajectory_complete")==0&&limited.at("proved_until")=="1/8"&&
            limited.at("verification")=="step_limit_reached",
        "A short allowed run failed to retain its two accepted slabs.");
    input["entries"][0]="2+(r-1)^2/32";
    const auto incompatible=solve(input);
    require(incompatible.at("verification")=="history_derivative_mismatch"&&
            incompatible.at("slab_count")==0&&!incompatible.contains("entries"),
        "The operation certified incompatible history and right-hand initial derivatives.");
    input["lag"]={"-1/4"};
    require(solve(input).at("verification")=="initial_lag_nonpositive",
        "A nonpositive initial lag was accepted.");
    input["lag"]={"1/3"};
    require(solve(input).at("verification")=="initial_history_domain_failed",
        "An initial delayed argument outside the supplied history was accepted.");
    input["lag"]={"1/4+t/t-1"};
    bool rejected=false;
    try {(void)solve(input);}
    catch(const Error& failure){rejected=failure.status==1;}
    require(rejected,"A removable source pole was admitted into the unconditional input.");
}

void grazingWithPreservedConstraint() {
    Json request={{"event_grazing",true},{"time","t"},{"variables",{"x","u"}},
        {"delayed",{"z","v"}},{"delayed_derivatives",{"s","r"}},{"entries",{"2*u*r","r"}},
        {"history",{"(t-9/64)^2","t-9/64"}},{"lag",{"1/4"}},
        {"history_lower","-1/2"},{"upper","1/4"},{"step","1/4"},
        {"events",{"x"}},{"event_invariants",{"x-u^2"}}};
    const auto proof=solve(request);
    require(proof.at("trajectory_complete")==1&&proof.at("event_invariants_verified")==1&&
            proof.at("event_grazing_count")==1&&proof.at("event_crossing_count")==0&&
            proof.at("event_coverage_complete")==1,
        "The unsquared event with a preserved invariant failed to certify a single grazing contact.");
    const auto& witness=proof.at("event_brackets").front();
    require(witness.at("classification")=="unique_grazing_contact"&&witness.at("multiplicity")==2&&
            witness.at("touch_side")==1&&witness.contains("invariant_reduction")&&
            number(witness.at("lower"))<Rational(9)/64&&number(witness.at("upper"))>Rational(9)/64,
        "The invariant grazing witness did not enclose the contact or record its supporting identity.");
    auto boundary=request;
    boundary["history"]={"(t-1/8)^2","t-1/8"};
    boundary["step"]="1/8";
    const auto exactContact=solve(boundary);
    require(exactContact.at("slab_count")==2&&exactContact.at("event_grazing_count")==1&&
            exactContact.at("event_coverage_complete")==1,
        "A grazing contact on a shared slab boundary was missed or counted twice.");
    const auto& endpoint=exactContact.at("event_brackets").front();
    require(number(endpoint.at("lower"))==Rational(1)/8&&number(endpoint.at("upper"))==Rational(1)/8&&
            endpoint.contains("one_sided_support_window"),
        "The exact contact did not retain its singleton time and supporting window.");

    request["entries"][0]="2*u*r+1/10";
    request["history"][0]="(t-9/64)^2+t/10";
    const auto invalid=solve(request);
    require(invalid.at("trajectory_complete")==1&&invalid.at("event_invariants_verified")==0&&
            invalid.at("event_grazing_count")==0&&
            invalid.at("event_invariant_proof").at("verification")=="invariance_identity_unresolved",
        "An unpreserved invariant was allowed to claim a grazing contact.");
    request["entries"][0]="2*u*r";
    request["history"][0]="(t-9/64)^2+1/300";
    const auto wrongInitial=solve(request);
    require(wrongInitial.at("trajectory_complete")==1&&wrongInitial.at("event_invariants_verified")==0&&
            wrongInitial.at("event_grazing_count")==0&&
            wrongInitial.at("event_invariant_proof").at("verification")=="initial_identity_unresolved",
        "An invariant with the wrong initial value was accepted.");

    request.erase("event_invariants");
    request["events"]=Json::array({"-u^4*(1+t)","u^2+1/300"});
    const auto power=solve(request);
    require(power.at("event_grazing_count")==1&&power.at("event_coverage_complete")==1&&
            power.at("event_brackets").front().at("multiplicity")==4&&
            power.at("event_brackets").front().at("touch_side")==-1,
        "The exact fourth-order factor or the separated negative cofactor was not retained.");
#ifdef PENTA_HAVE_FLINT
    request["events"]=Json::array({"u^2-2*u+1"});
    request["history"][0]="(t+55/64)^2";
    request["history"][1]="t+55/64";
    const auto expanded=solve(request);
    require(expanded.at("event_grazing_count")==1&&expanded.at("event_coverage_complete")==1,
        "The expanded square did not recover its exact polynomial factor certificate.");
    request["analytic"]=true;
    request["events"]=Json::array({"sin(u-1)^2*(1+t)"});
    require(solve(request).at("event_grazing_count")==1,
        "An explicit even power of a transverse analytic factor was not certified.");
#endif
}

void largerNeutralBound() {
    Json input={{"time","t"},{"variables",Json::array()},{"delayed",Json::array()},
        {"delayed_derivatives",Json::array()},{"entries",Json::array()},{"history",Json::array()},
        {"lag",{"1/8"}},{"history_lower","-1/4"},{"upper","1/2"},{"step","1/128"}};
    for(unsigned i=0;i<16;++i) {
        auto axis=std::to_string(i+1);
        input["variables"].push_back("x"+axis);
        input["delayed"].push_back("z"+axis);
        input["delayed_derivatives"].push_back("r"+axis);
        input["entries"].push_back("r"+axis);
        input["history"].push_back("1+t");
    }
    const auto report=solve(input);
    const auto& bound=report.at("endpoint_bounds").at(15);
    require(report.at("state_count")==16&&report.at("trajectory_complete")==1&&
            report.at("slab_count")==64&&report.at("value_truncated")==1&&
            report.at("entries").size()<=4096&&report.at("slabs").size()==64&&
            number(bound.at(0))==Rational(3)/2&&number(bound.at(1))==Rational(3)/2,
        "Larger neutral systems must keep complete proof data and a bounded symbolic value table.");
}

#ifdef PENTA_HAVE_FLINT
void retardedContinuousHistoryAndGrazingJets() {
    Json input={{"time","t"},{"variables",{"x"}},{"delayed",{"z"}},
        {"entries",{"1+sin(z)^2"}},{"rhs_denominator",{"2+cos(x)"}},
        {"history",{"1+t","3/2+2*t"}},{"history_columns",2},{"history_knots",{"-1/2"}},
        {"lag",{"1/4+(1-cos(x))/32"}},{"history_lower","-1"},
        {"upper","1/2"},{"step","1/32"},{"analytic",true}};
    const auto retarded=solve(input,"certify_retarded_delay");
    require(retarded.at("trajectory_complete")==1&&retarded.at("post_zero_slabs").get<unsigned>()>0&&
            retarded.at("history_piece_count")==2,
        "Analytic retarded propagation with a C0 history corner did not use its computed past.");
    input["history"][1]="2+2*t";
    require(solve(input,"certify_retarded_delay").at("verification")=="history_piece_value_mismatch",
        "A discontinuous retarded history was accepted.");

    input={{"time","t"},{"variables",{"x"}},{"delayed",{"z"}},{"entries",{"1+(z-1)^2"}},
        {"history",{"1"}},{"lag",{"1/2"}},{"history_lower","-1"},{"upper","1/2"},{"step","1/4"},
        {"events",{"x-1-t+1-cos(t-1/8)",
            "x-1-t+cos(t-1/8)-1+(t-1/8)^2/2","x-1-t+sin(t-1/8)-(t-1/8)"}},
        {"event_jet_order",4},{"event_contact_times",{"1/8"}},{"analytic",true}};
    const auto jets=solve(input,"certify_retarded_delay");
    require(jets.at("trajectory_complete")==1&&jets.at("event_jet_count")==3&&
            jets.at("event_grazing_count")==2&&jets.at("event_crossing_count")==1,
        "Factor-free exact event jets missed a quadratic, quartic or cubic event.");
    const auto& brackets=jets.at("event_brackets");
    for(unsigned order=2;order<=4;++order) {
        const auto found=std::ranges::find_if(brackets,[&](const auto& bracket) {
            return bracket.value("multiplicity",0u)==order;
        });
        require(found!=brackets.end()&&found->at("lower")=="1/8"&&found->at("upper")=="1/8",
            "A verified contact did not retain its exact time and multiplicity.");
    }
    input["events"]={"x-1-t+1-cos(t-1/8)+1/1024"};
    require(solve(input,"certify_retarded_delay").at("event_jet_count")==0,
        "A near contact was mistaken for a proved zero jet.");
    input["events"]={"x-1-t+1-cos(t)","x-1-t+sin(t)-t"};
    input.erase("event_contact_times");
    const auto oneSided=solve(input,"certify_retarded_delay");
    require(oneSided.at("event_jet_count")==2&&oneSided.at("event_one_sided_count")==2&&
            oneSided.at("event_grazing_count")==0&&oneSided.at("event_crossing_count")==0,
        "One-sided Taylor contacts do not establish a two-sided grazing event or crossing.");
}

void elementaryHistoryDenominators() {
    Json input={{"time","t"},{"variables",{"x"}},{"delayed",{"z"}},{"delayed_derivatives",{"r"}},
        {"entries",{"t*r"}},{"history",{"1"}},{"history_denominator",{"2+cos(t)"}},
        {"lag",{"1/4"}},{"history_lower","-1/2"},{"upper","1/2"},{"step","1/32"},
        {"analytic",true}};
    const auto report=solve(input);
    const auto& initial=report.at("initial_bounds").at(0);
    require(report.at("trajectory_complete")==1&&report.at("symbolic_startup")==1&&
        number(initial.at(0))<=Rational(1)/3&&number(initial.at(1))>=Rational(1)/3&&
        report.at("post_zero_slabs").get<unsigned>()>0,
        "A neutral history with an analytic denominator failed its exact startup or guarded propagation.");
    input["history_denominator"]={"sin(t)"};
    const auto pole=solve(input);
    require(pole.at("trajectory_complete")==0&&pole.at("verification")=="history_analytic_denominator_not_separated",
        "A pole at the endpoint of an analytic history was accepted.");
}

void elementaryHistoriesAndFields() {
    Json request={{"analytic",true},{"time","t"},{"variables",{"x"}},
        {"delayed",{"z"}},{"delayed_derivatives",{"r"}},{"entries",{"1+(r-1)/8"}},
        {"history",{"1+t+t^2*(t+1/4)^2*sin(t)"}},{"lag",{"1/4"}},
        {"history_lower","-1/2"},{"upper","3/8"},{"step","1/32"}};
    const auto proof=solve(request);
    require(proof.at("trajectory_complete")==1&&proof.at("analytic")==1&&proof.at("slab_count")==12&&
            proof.at("verification")=="outward_analytic_method_of_steps_verified",
        "A neutral equation with a genuinely nonrational history was not certified.");
    const auto t=.125;
    const auto analytic=t+1+(t-.25)*(t-.25)*t*t*std::sin(t-.25)/8;
    const auto& bounds=proof.at("slabs").at(3).at("endpoint").at(0);
    require(number(bounds[0]).convert_to<double>()<analytic&&number(bounds[1]).convert_to<double>()>analytic&&
            number(bounds[1])-number(bounds[0])<Rational(1)/200,
        "The independent neutral method-of-steps solution escaped its endpoint enclosure.");

    Json piecewise=request;
    piecewise["history"]=Json::array({"1+t+t^2*(t+1/4)^2*sin(t)","1+t"});
    piecewise["history_knots"]=Json::array({"-1/4"});
    require(solve(piecewise).at("trajectory_complete")==1,"Exact first jets did not join an analytic and a rational piece.");
    piecewise["history"][0]="1+t+t^2*(t+1/4)*sin(t)";
    const auto junction=solve(piecewise).at("verification");
    require(junction=="history_piece_derivative_mismatch"||junction=="history_piece_derivative_identity_unresolved",
        "An analytic history derivative discontinuity was not detected.");
    piecewise=request;
    piecewise["history"][0]="1+t+t^2*sin(t)";
    require(solve(piecewise).at("verification")=="initial_delayed_history_not_exact",
        "An unresolved nonrational startup jet was accepted as an exact point.");
    piecewise=request;
    piecewise["analytic"]=false;
    bool refused=false;
    try { (void)solve(piecewise); }
    catch(const Error& failure) {refused=failure.status==1;}
    require(refused,"Analytic functions silently enabled the optional interval route.");

    request["history"]=Json::array({"1+t"});
    request["entries"]=Json::array({"1+sin(r-1)/8+(exp(x-1-t)-1)/64"});
    request["lag"]=Json::array({"1/4+sin(x-1-t)^2/64"});
    const auto analyticFlow=solve(request);
    const auto& end=analyticFlow.at("endpoint_bounds").at(0);
    require(analyticFlow.at("trajectory_complete")==1&&analyticFlow.at("dense_expression_count")==2&&
            number(end[0])<=Rational(11)/8&&number(end[1])>=Rational(11)/8,
        "Analytic neutral feedback and a state-dependent analytic lag failed the manufactured exact trajectory.");

    request["history"]=Json::array({"exp(1)*(1+t)+t^2*(t+1/4)^2*sin(t)"});
    request["entries"]=Json::array({"r"});
    request["lag"]=Json::array({"1/4"});
    const auto symbolic=solve(request);
    const auto& symbolicEnd=symbolic.at("slabs").at(3).at("endpoint").at(0);
    const auto expected=std::exp(1.)*(1+t)+(t-.25)*(t-.25)*t*t*std::sin(t-.25);
    require(symbolic.at("trajectory_complete")==1&&symbolic.at("symbolic_startup")==1&&
            number(symbolicEnd[0]).convert_to<double>()<expected&&number(symbolicEnd[1]).convert_to<double>()>expected,
        "An exact nonrational startup jet failed symbolic compatibility or its outward enclosure.");

    request["history"]=Json::array({"1+t"});
    request["events"]=Json::array({"sin(x-73/64)","(t-9/64)^2","x+7"});
    const auto tracked=solve(request);
    require(tracked.at("trajectory_complete")==1&&tracked.at("event_count")==3&&
        tracked.at("event_crossing_count")==1&&tracked.at("event_unresolved_pairs").get<unsigned>()>0&&
        tracked.at("event_coverage_complete")==0,"Neutral event certification confused a transverse crossing with grazing.");
    const auto& candidates=tracked.at("event_brackets");
    const auto bracket=std::ranges::find_if(candidates,[](const auto& event) {
        return event.at("classification")=="unique_transverse_crossing";
    });
    require(bracket!=candidates.end()&&bracket->at("event")==1&&bracket->at("direction")==1&&
            number(bracket->at("lower"))<Rational(9)/64&&number(bracket->at("upper"))>Rational(9)/64,
        "The certified neutral event bracket does not contain the independent crossing.");
    request["events"]=Json::array({"sin(x-73/64)","x+7"});
    require(solve(request).at("event_coverage_complete")==1,
        "Every transverse and excluded event slab should receive complete classification.");

    request["upper"]="1/4";
    request["step"]="1/4";
    request["events"]=Json::array({"(x-67/64)*(x-73/64)"});
    request["event_bisections"]=0;
    require(solve(request).at("event_crossing_count")==0,
        "A whole slab with matching endpoint signs cannot prove these individual crossings.");
    request["event_bisections"]=4;
    const auto twoCrossings=solve(request);
    require(twoCrossings.at("trajectory_complete")==1&&twoCrossings.at("slab_count")==1&&
            twoCrossings.at("event_crossing_count")==2&&twoCrossings.at("event_coverage_complete")==1,
        "Subdividing one certified solution slab did not isolate the two hidden crossings.");
}
#endif

} // namespace

int main() {
    try {
        mixedLagsAndSolvedHistory();
        strictCausalityAndFinitePrefix();
        twoCoordinateHistoryAndRejections();
        rationalPiecesAndSparseCoordinates();
        retainPrefixBeforePole();
        denseDelayAndField();
        grazingWithPreservedConstraint();
        largerNeutralBound();
#ifdef PENTA_HAVE_FLINT
        retardedContinuousHistoryAndGrazingJets();
        elementaryHistoryDenominators();
        elementaryHistoriesAndFields();
#endif
        std::cout<<"Verified outward rational neutral-delay bounds and guarded continuation.\n";
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
