#include "symbolic_flint.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <cmath>
#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Json=nlohmann::json;
using Integer=boost::multiprecision::cpp_int;
using Rational=boost::multiprecision::cpp_rational;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeFlint;

void check(bool valid,const char* message) {
    if(!valid)throw std::runtime_error(message);
}

Rational decode(const Json& bound) {
    Rational value(bound.at("mantissa").get<std::string>());
    const auto exponent=std::stoi(bound.at("exponent2").get<std::string>());
    if(exponent<0)value/=Integer(1)<<static_cast<unsigned>(-exponent);
    else value*=Integer(1)<<static_cast<unsigned>(exponent);
    return value;
}

bool encloses(const Json& bound,const Rational& exact) {
    return decode(bound.at(0))<=exact && exact<=decode(bound.at(1));
}

Json request(std::string expression,std::string elapsed) {
    return {{"variables",{"x"}},{"entries",{std::move(expression)}},{"initial",{"1"}},
            {"initial_columns",1},{"time",std::move(elapsed)},{"bits",128}};
}

Json certify(const Json& input) {
    ScalarContext context;
    return executeFlint(context,input,"certify_nonlinear_flow").value();
}

void certifiedHistoryEvents() {
    Json input={{"entries",{"x"}},{"variables",{"x"}},{"time","t"},{"delayed",{"z"}},{"history",{"1"}},
        {"lag","t+1+(x-6/5)^2-1/400"},{"history_lower","-2"},{"upper","2/5"},{"sources",{"-1"}},
        {"max_depth",12},{"max_steps",1024}};
    const auto run=[&] {
        ScalarContext context;
        return executeFlint(context,input,"certified_history_delay_events").value();
    };
    const auto both=run();
    check(both["coverage_complete"]==1&&both["event_count"]==2&&both["unresolved_count"]==0,
          "Validated history flow did not separate both hidden crossings.");
    const auto& bounds=both["entries"];
    const auto approximate=[](const Json& source){return Rational(source.get<std::string>()).convert_to<double>();};
    for(std::size_t i=0;i<2;++i) {
        const auto root=std::log(i==0?1.15:1.25);
        check(approximate(bounds[4*i])<root&&root<approximate(bounds[4*i+1])&&
              bounds[4*i+3]==(i==0?"1":"-1"),"A certified crossing did not enclose its independent analytical root.");
    }
    input["max_steps"]=1;
    const auto partial=run();
    check(partial["coverage_complete"]==0&&partial["event_count"]==0,
          "A search with hidden events and insufficient subdivision claimed completeness.");
    input["max_steps"]=1024;
    input["lag"]="t+1+(x-6/5)^2";
    const auto contact=run();
    check(contact["coverage_complete"]==0&&contact["event_count"]==0,
          "A possible tangency was claimed as a certified transverse crossing.");
    input["lag"]="1/8";
    const auto advanced=run();
    check(advanced["trajectory_complete"]==0&&advanced["coverage_complete"]==0,
          "History-phase integration silently used a positive delayed time.");

    input["entries"]={"-z"};
    input["history"]={"1+t"};
    input["upper"]="1/5";
    input["lag"]="4/5+x/10";
    input["sources"]={"-4/5"};
    const auto dependent=run();
    check(dependent["coverage_complete"]==1&&dependent["event_count"]==1,
          "A genuinely delayed differential RHS did not use the prescribed history.");
}

void propagatedDelayEvents() {
    Json input={{"entries",{"z"}},{"variables",{"x"}},{"time","t"},{"delayed",{"z"}},{"history",{"1"}},
        {"lag","1/2"},{"history_lower","-1"},{"upper","1"},{"sources",{"-1/4","1/4"}},
        {"pieces",32},{"propagate",1}};
    const auto run=[&] {
        ScalarContext context;
        return executeFlint(context,input,"certified_history_delay_events").value();
    };
    const auto solution=run();
    const auto evidence=Json::parse(solution.at("proof_report").get<std::string>());
    check(solution["coverage_complete"]==1&&solution["event_count"]==2&&solution["post_zero_slabs"].get<unsigned>()>0,
          "The constant delay did not certify both crossings across the history junction.");
    for(std::size_t i=0;i<2;++i) {
        const auto& event=evidence.at("events").at(i);
        const Rational target=Rational(1+2*i)/4;
        const Rational lower(event.at("lower").get<std::string>()),upper(event.at("upper").get<std::string>());
        check(lower<target&&target<upper&&event.at("direction")==1,
              "The crossing at an exact mesh boundary escaped its certified bracket.");
    }
    const auto endpoint=evidence.at("last_state_bounds").at(0);
    check(encloses(endpoint,Rational(17)/8)&&decode(endpoint.at(1))-decode(endpoint.at(0))<Rational(1)/50,
          "Computed history did not give a narrow enclosure of the analytic endpoint.");

    // The first phase is x=1+t. After q(t)=0, the delay refers to that
    // phase, so the next exact equation is x'=1/2+t-x/20.
    input["lag"]="1/2+x/20";
    input["sources"]={"1/10"};
    const auto variable=run();
    const auto variableEvidence=Json::parse(variable.at("proof_report").get<std::string>());
    check(variable["coverage_complete"]==1&&variable["event_count"]==1&&variable["post_zero_slabs"].get<unsigned>()>0,
          "The propagated method did not enclose the state-dependent delay.");
    const auto root=variableEvidence.at("events").at(0);
    check(Rational(root.at("lower").get<std::string>())>Rational(13)/20&&
          Rational(root.at("upper").get<std::string>())<Rational(3)/4,
          "The state-dependent crossing missed the independently bounded root window.");

    input["max_steps"]=4;
    const auto truncated=run();
    const auto prefix=Json::parse(truncated.at("proof_report").get<std::string>());
    check(truncated["trajectory_complete"]==0&&truncated["coverage_complete"]==0&&
          prefix["covered_through"]=="1/8"&&prefix["termination"]=="step_budget_exhausted",
          "A limited retarded run lost its certified prefix or claimed completion.");

    input["lag"]="0";
    const auto advanced=run();
    const auto blocked=Json::parse(advanced.at("proof_report").get<std::string>());
    check(advanced["trajectory_complete"]==0&&advanced["event_count"]==0&&blocked["covered_through"]=="0",
          "The validated retarded solver accepted a zero lag.");

    input["entries"]={"z+w"};
    input["delayed"]={"z","w"};
    input["lag"]={"1/2","3/4"};
    input["sources"]={"1/8"};
    input["max_steps"]=512;
    const auto two=run();
    const auto twoEvidence=Json::parse(two.at("proof_report").get<std::string>());
    check(two["coverage_complete"]==1&&two["event_count"]==2&&two["lag_count"]==2&&two["columns"]==5,
          "The simultaneous two-lag proof did not complete both event tracks.");
    const auto& twoEndpoint=twoEvidence.at("last_state_bounds").at(0);
    check(encloses(twoEndpoint,Rational(53)/16)&&decode(twoEndpoint.at(1))-decode(twoEndpoint.at(0))<Rational(1)/20,
          "The two certified histories missed the analytic endpoint.");
    for(std::size_t i=0;i<2;++i) {
        const auto& event=twoEvidence.at("events").at(i);
        const Rational expected=Rational(5+2*i)/8;
        check(event.at("lag")==i+1&&Rational(event.at("lower").get<std::string>())<expected&&
              Rational(event.at("upper").get<std::string>())>expected,
              "A simultaneous lag lost its event isolation or ordering.");
    }

    // A second lag that reaches outside prescribed or previously enclosed history
    // must invalidate the slab even when the first delay is admissible.
    input["lag"]={"1/2","2"};
    const auto wrongHistory=run();
    check(wrongHistory["trajectory_complete"]==0&&wrongHistory["event_count"]==0,
          "A two-lag proof ignored an unavailable history argument.");

    input["entries"]={"z2+w2","0"};
    input["variables"]={"x","y"};
    input["delayed"]={"z1","z2","w1","w2"};
    input["history"]={"1","1"};
    input["lag"]={"1/2+x/40","3/4+y/40"};
    input["sources"]={"1/20"};
    const auto mapped=run();
    const auto mappedEvidence=Json::parse(mapped.at("proof_report").get<std::string>());
    const auto& mappedBounds=mappedEvidence.at("last_state_bounds");
    check(mapped["coverage_complete"]==1&&mapped["event_count"]==2&&
          encloses(mappedBounds.at(0),3)&&encloses(mappedBounds.at(1),1),
          "The variable-delay vector test lost consistent lag-major indexing.");
    const Rational expectedRoots[2]={Rational(23)/38,Rational(33)/40};
    for(std::size_t i=0;i<2;++i) {
        const auto& event=mappedEvidence.at("events").at(i);
        check(Rational(event.at("lower").get<std::string>())<expectedRoots[i]&&
              Rational(event.at("upper").get<std::string>())>expectedRoots[i],
              "A variable-delay vector crossing missed its analytically determined root.");
    }

    input["variables"]={"x","y","z"};
    input["delayed"]={"a1","a2","a3","b1","b2","b3","c1","c2","c3"};
    input["history"]={"1","1","1"};
    input["entries"]={"a2+b2+c2","0","0"};
    input["lag"]={"1/4","1/2","3/4"};
    input["sources"]={"1/8"};
    const auto maximal=run();
    const auto maximalEvidence=Json::parse(maximal.at("proof_report").get<std::string>());
    check(maximal["coverage_complete"]==1&&maximal["lag_count"]==3&&maximal["event_count"]==3&&
          encloses(maximalEvidence.at("last_state_bounds").at(0),4),
          "The three-state and three-lag boundary case did not certify the analytic solution.");
}

void periodicExclusion() {
    Json input={{"entries",{"-y","x","x^2-4*x+4"}},{"variables",{"x","y","z"}},
        {"lower",{"0","0","0"}},{"upper",{"1","1","1"}},{"weight",{"0","0","1"}},{"max_boxes",128}};
    const auto run=[&] {
        ScalarContext context;
        return executeFlint(context,input,"exclude_periodic_orbits").value();
    };
    const auto spatial=run();
    check(spatial["orbit_excluded"]==1&&spatial["sign"]==1&&spatial["boxes_attempted"].get<unsigned>()>1,
          "Whole-box orbit exclusion failed to certify the strictly positive nonlinear spatial drift.");
    const auto proof=Json::parse(spatial.at("proof_report").get<std::string>());
    check(decode(proof.at("strict_margin"))>0,"A strict orbit exclusion lacks a positive certified margin.");

    input={{"entries",{"y","-x-y"}},{"variables",{"x","y"}},{"lower",{"-2","-2"}},
        {"upper",{"2","2"}},{"method","bendixson"}};
    const auto damped=run();
    check(damped["orbit_excluded"]==1&&damped["sign"]==-1,"The planar negative divergence exclusion failed.");
    input["entries"]={"-y","x"};
    input["max_boxes"]=2;
    const auto center=run();
    check(center["orbit_excluded"]==0&&center["outcome"]=="box_budget_exhausted",
          "A missing divergence sign was misclassified as a periodic exclusion.");

    input["entries"]={"-y","x","0"};
    input["variables"]={"x","y","z"};
    input["lower"]={"-2","-2","-2"};
    input["upper"]={"2","2","2"};
    try {(void)run();}
    catch(const Error& error){check(error.status==1,"A spatial Bendixson refusal had the wrong status.");return;}
    throw std::runtime_error("The planar Bendixson theorem was applied in three dimensions.");
}

void scalarFlow() {
    auto input=request("x^2","1/2");
    auto result=certify(input);
    check(result.at("outcome")=="enclosed"&&result.at("verification")=="interval_certified"&&
          result.at("rows")==1&&result.at("columns")==2&&result.at("entries").size()==2,
          "A regular quadratic flow did not produce its endpoint certificate.");
    const auto point=result.at("last_certified_bounds").at(0);
    check(encloses(point,Rational(2))&&decode(point.at(1))-decode(point.at(0))<Rational(1)/10,
          "The quadratic endpoint bounds missed 2 or grew too wide.");
    Rational end=0;
    for(const auto& slab:result.at("slabs")) {
        const Rational from(slab.at("from").get<std::string>()),to(slab.at("to").get<std::string>());
        check(from==end && from<to && decode(slab.at("contraction_upper"))<1,
              "The certified slab sequence is not a strict contraction cover.");
        check(encloses(slab.at("tube_bounds").at(0),1/(1-from))&&
              encloses(slab.at("tube_bounds").at(0),1/(1-to))&&
              encloses(slab.at("endpoint_bounds").at(0),1/(1-to)),
              "A certified slab missed the analytic quadratic solution.");
        end=to;
    }
    check(end==Rational(1)/2,"The certified slabs did not reach the requested time.");

    input["time"]="-1/2";
    const auto backward=certify(input);
    check(backward.at("certified_time")=="-1/2"&&backward.at("outcome")=="enclosed"&&
          encloses(backward.at("last_certified_bounds").at(0),Rational(2)/3),
          "Backward quadratic propagation missed the analytic endpoint.");
}

void initialBoxAndNonautonomous() {
    auto box=request("-x^2","1/4");
    box["initial"]={"1","2"};
    box["initial_columns"]=2;
    box["pieces"]=32;
    const auto bounded=certify(box);
    check(bounded.at("outcome")=="enclosed"&&encloses(bounded.at("last_certified_bounds").at(0),Rational(4)/5)&&
          encloses(bounded.at("last_certified_bounds").at(0),Rational(4)/3),
          "The validated box did not include both extreme initial trajectories.");

    const Json driven={{"variables",{"x","t"}},{"entries",{"t*x^2"}},{"initial",{"1"}},
                       {"initial_columns",1},{"non_autonomous",1},{"t0","1"},{"time","1/4"}};
    const auto timeDependent=certify(driven);
    check(timeDependent.at("outcome")=="enclosed"&&timeDependent.at("certified_time")=="5/4"&&
          encloses(timeDependent.at("last_certified_bounds").at(0),Rational(32)/23),
          "Time-dependent propagation missed the exact rational endpoint.");

    const Json coupled={{"variables",{"x","y"}},{"entries",{"y^2","0"}},{"initial",{"1","2"}},
                        {"initial_columns",1},{"time","1/4"}};
    const auto vector=certify(coupled);
    check(vector.at("outcome")=="enclosed"&&vector.at("state_count")==2&&
          encloses(vector.at("last_certified_bounds").at(0),Rational(2))&&
          encloses(vector.at("last_certified_bounds").at(1),Rational(2)),
          "Validated vector flow lost a component.");
}

void variationalFlow() {
    auto input=request("x^2","1/10");
    input["initial"]={"1","11/10"};
    input["initial_columns"]=2;
    input["variational"]=1;
    const auto result=certify(input);
    check(result.at("variational_verified")==1&&result.at("variation_rows")==1&&
          encloses(result.at("variation_bounds").front(),Rational(100)/81)&&
          encloses(result.at("variation_bounds").front(),Rational(10000)/7921)&&
          result.at("slabs").front().contains("local_variation_bounds"),
          "The certified variational enclosure missed an exact derivative from the initial box.");

    const auto backward=certify({{"variables",{"x","t"}},{"entries",{"t*x^2"}},{"initial",{"1"}},
        {"initial_columns",1},{"non_autonomous",1},{"variational",1},{"t0","1"},{"time","-1/4"}});
    check(backward.at("variational_verified")==1&&
          encloses(backward.at("variation_bounds").front(),Rational(1024)/1521),
          "The backward nonautonomous variation missed its exact sensitivity.");

    const auto coupled=certify({{"variables",{"x","y","a","b","c","d"}},
        {"entries",{"y^2","0","0","0","0","0"}},{"initial",{"1","2","0","0","0","0"}},
        {"initial_columns",1},{"time","1/4"},{"variational",1}});
    const auto& derivatives=coupled.at("variation_bounds");
    check(coupled.at("variational_verified")==1&&coupled.at("variation_rows")==36&&
          encloses(derivatives.at(0),Rational(1))&&encloses(derivatives.at(1),Rational(1))&&
          encloses(derivatives.at(6),Rational(0))&&encloses(derivatives.at(35),Rational(1)),
          "The six-state matrix composition lost a shear derivative or row/column order.");

    input["max_steps"]=1;
    const auto partial=certify(input);
    check(partial.at("variational_verified")==0&&partial.at("certified_steps")==1&&
          partial.contains("variation_bounds")&&!partial.contains("entries"),
          "A partial variational flow lost its proven prefix or claimed a complete endpoint.");
}

void elementaryFlow() {
    const auto sine=certify({{"variables",{"x","t"}},{"entries",{"sin(t)"}},{"initial",{"0"}},
        {"initial_columns",1},{"non_autonomous",1},{"variational",1},{"time","1"}});
    // Alternating sums strictly enclose the analytic endpoint 1-cos(1).
    const Rational sineLower=Rational(1)/2-Rational(1)/24+Rational(1)/720-Rational(1)/40320;
    const Rational sineUpper=sineLower+Rational(1)/3628800;
    check(sine.at("outcome")=="enclosed"&&sine.at("variational_verified")==1&&
          encloses(sine.at("last_certified_bounds").front(),sineLower)&&
          encloses(sine.at("last_certified_bounds").front(),sineUpper)&&
          encloses(sine.at("variation_bounds").front(),Rational(1)),
          "A time-dependent sine flow missed its analytic endpoint or variation.");

    auto exponential=request("exp(-x)","-1/4");
    exponential["initial"]={"0"};
    exponential["variational"]=1;
    const auto reverse=certify(exponential);
    Rational term=Rational(1)/4,logUpper=0;
    for(unsigned n=1;n<=9;++n) {
        logUpper-=term/n;
        term/=4;
    }
    const Rational logLower=logUpper-term/(Rational(1)-Rational(1)/4);
    check(reverse.at("outcome")=="enclosed"&&reverse.at("variational_verified")==1&&
          encloses(reverse.at("last_certified_bounds").front(),logLower)&&
          encloses(reverse.at("last_certified_bounds").front(),logUpper)&&
          encloses(reverse.at("variation_bounds").front(),Rational(4)/3),
          "Backward exponential flow did not enclose log(3/4) and its exact sensitivity.");

    auto squareRoot=request("sqrt(x)","1/4");
    squareRoot["variational"]=1;
    const auto positive=certify(squareRoot);
    check(positive.at("outcome")=="enclosed"&&positive.at("variational_verified")==1&&
          encloses(positive.at("last_certified_bounds").front(),Rational(81)/64)&&
          encloses(positive.at("variation_bounds").front(),Rational(9)/8),
          "The positive square-root domain did not enclose its analytic state and derivative.");
    squareRoot["initial"]={"0"};
    const auto branchPoint=certify(squareRoot);
    check(branchPoint.at("outcome")=="inconclusive"&&branchPoint.at("certified_steps")==0&&
          branchPoint.at("termination")=="initial_domain_unproved",
          "A square-root branch point was treated as an analytic initial domain.");

    const auto pole=certify({{"variables",{"x","t"}},{"entries",{"log(1-t)"}},{"initial",{"0"}},
        {"initial_columns",1},{"non_autonomous",1},{"variational",1},{"time","2"},{"pieces",4}});
    const Rational end(pole.at("certified_time").get<std::string>());
    check(pole.at("outcome")=="inconclusive"&&end>0&&end<1&&
          pole.at("variational_verified")==0&&!pole.contains("entries"),
          "A logarithmic boundary was crossed or an independently certified prefix was lost.");

    bool rejected=false;
    try { (void)certify(request("abs(x)","1/4")); }
    catch(const Error& error) { rejected=error.status==1; }
    check(rejected,"Nonsmooth absolute-value fields should be rejected by the analytic enclosure.");
}

void failureEvidence() {
    auto limited=request("x^2","1/2");
    limited["max_steps"]=2;
    auto partial=certify(limited);
    check(partial.at("outcome")=="inconclusive"&&partial.at("termination")=="step_budget_exhausted"&&
          partial.at("certified_steps")==2&&partial.at("certified_time")=="1/16"&&
          partial.at("evidence")=="interval_certified_prefix"&&!partial.contains("entries"),
          "A truncated flow claimed a complete endpoint or lost its certified prefix.");

    auto crossing=request("x/x","1/4");
    crossing["initial"]={"-1","1"};
    crossing["initial_columns"]=2;
    const auto pole=certify(crossing);
    check(pole.at("termination")=="initial_domain_unproved"&&pole.at("certified_steps")==0&&
          pole.at("evidence")=="unchecked"&&!pole.contains("entries"),
          "Cancelling a quotient unconditionally removed its original pole domain.");

    auto nearBlowup=request("x^2","2");
    nearBlowup["pieces"]=1;
    nearBlowup["max_halvings"]=0;
    const auto unresolved=certify(nearBlowup);
    check(unresolved.at("outcome")=="inconclusive"&&!unresolved.contains("entries"),
          "The solver claimed an endpoint after the analytic solution had blown up.");

    auto adaptive=request("x^2","1/2");
    adaptive["pieces"]=1;
    const auto refined=certify(adaptive);
    check(refined.at("outcome")=="enclosed"&&refined.at("steps_attempted").get<unsigned>()>refined.at("certified_steps").get<unsigned>()&&
          encloses(refined.at("last_certified_bounds").at(0),Rational(2)),
          "A failed coarse slab did not adapt to a safe certified cover.");
}
} // namespace

int main() {
    try {
        scalarFlow();
        certifiedHistoryEvents();
        propagatedDelayEvents();
        periodicExclusion();
        initialBoxAndNonautonomous();
        variationalFlow();
        elementaryFlow();
        failureEvidence();
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
    return 0;
}
