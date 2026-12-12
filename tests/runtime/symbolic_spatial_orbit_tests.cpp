#include "modules/symbolic_flint.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

using namespace penta::symbolic::core;
using Json=nlohmann::json;

namespace {

const Json coupledField={
    "x*(1-x^2-y^2)/8-y+(z-x^2+y^2)/32",
    "y*(1-x^2-y^2)/8+x",
    "(x^2-y^2)*(1-x^2-y^2)/4-4*x*y+x*(z-x^2+y^2)/16-(z-x^2+y^2)/2"
};

void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

Json findOrbit(ScalarContext& context,Json extra=Json::object()) {
    Json request={{"variables",{"x","y","z"}},{"entries",coupledField},
                  {"section",{"0","64","1"}},{"offset","1"},
                  {"lower",{"9998/10000","9998/10000","62831/10000"}},
                  {"upper",{"10002/10000","10002/10000","62833/10000"}},
                  {"node_radius","1/5000"},{"segments",8},{"pieces",12},{"order",5}};
    request.update(extra);
    return executeFlint(context,request,"discover_spatial_orbit").value();
}

void coupledDiscovery() {
    ScalarContext context;
    const auto result=findOrbit(context);
    if(result.at("orbit_exists")!=1)std::cerr<<result.dump(2)<<'\n';
    require(result.at("verification")=="interval_certified"&&result.at("orbit_exists")==1&&
            result.at("unique_in_shooting_box")==1&&result.at("section_transverse")==1,
            "The coupled spatial periodic orbit was not certified.");
    const double period=2*std::numbers::pi;
    require(result.at("has_binary64_period")==1&&result.at("period_lower").get<double>()<=period&&
            result.at("period_upper").get<double>()>=period,
            "The checked period enclosure missed the analytical period.");
    const auto& proof=result.at("data");
    require(proof.at("initial_state").size()==3&&proof.at("section_pivot")=="y"&&
            proof.at("shooting_enclosure").size()==24&&proof.at("least_period_verified")==false&&
            proof.at("fixed_point_exists")==true&&proof.at("fixed_point_unique_in_shooting_box")==true&&
            proof.at("nonstationary")==true,
            "The report omitted essential evidence or overstated the period claim.");
}

void fourStateDiscovery() {
    ScalarContext context;
    auto field=coupledField;
    field[0]=field[0].get<std::string>()+"+w/64";
    field.push_back("-w/2");
    const auto result=findOrbit(context,{{"variables",{"x","y","z","w"}},{"entries",field},
        {"section",{"0","64","1","0"}},
        {"lower",{"9998/10000","9998/10000","-1/5000","62831/10000"}},
        {"upper",{"10002/10000","10002/10000","1/5000","62833/10000"}}});
    if(result.at("orbit_exists")!=1)std::cerr<<result.dump(2)<<'\n';
    require(result.at("orbit_exists")==1&&result.at("state_count")==4&&
        result.at("data").at("initial_state").size()==4,
        "Adding a coupled fourth state must still give a certified spatial orbit.");
}

Json searchOrbit(ScalarContext& context,const Json& field,Json options) {
    Json request={{"variables",{"x","y","z"}},{"entries",field},
                  {"section",{"0","64","1"}},{"offset","1"},
                  {"lower",{"99999999/100000000","99999999/100000000","628318530/100000000"}},
                  {"upper",{"100000002/100000000","100000002/100000000","628318533/100000000"}},
                  {"segments",8},{"pieces",16},{"order",8}};
    request.update(options);
    return executeFlint(context,request,"search_spatial_orbits").value();
}

void boundedCoverageAndLeastPeriod() {
    ScalarContext proper;
    const auto local=findOrbit(proper,{{"least_period",1},{"least_period_pieces",96}});
    require(local.at("orbit_exists")==1&&local.at("least_period_verified")==1,
        "The local transverse orbit must have a certified least period.");

    require(local.at("data").at("least_period").at("monotone_departure_slabs").get<int>()>0&&
        local.at("data").at("least_period").at("slabs_checked")==96,
        "The proof must cover departure from the section and every continuous slab through half the period.");

    ScalarContext repeated;
    const auto twice=findOrbit(repeated,{{"lower",{"9998/10000","9998/10000","125663/10000"}},
        {"upper",{"10002/10000","10002/10000","125665/10000"}},
        {"segments",16},{"least_period",1}});
    require(twice.at("orbit_exists")==1&&twice.at("least_period_verified")==0&&
        twice.at("data").at("least_period").at("status")=="unresolved",
        "A double traversal must never be certified as a least period.");

    ScalarContext search;
    const auto orbit=searchOrbit(search,coupledField,{{"max_boxes",31},{"least_period",1}});
    if(orbit.at("root_count")!=1||orbit.at("least_period_verified_count")!=1)
        std::cerr<<orbit.dump(2)<<'\n';
    require(orbit.at("coverage_complete")==1&&orbit.at("unresolved_boxes")==0&&
        orbit.at("root_count")==1&&orbit.at("least_period_verified_count")==1,
        "The bounded search failed to cover a box containing one coupled orbit.");
    const auto& root=orbit.at("data").at("roots").front();
    const auto period=2*std::numbers::pi;
    require(root.at("period_lower").get<double>()<=period&&root.at("period_upper").get<double>()>=period,
        "The bounded search period enclosure missed the analytical least period.");

    // x(t)=x(0)+t. Direct intervals on the whole seed overlap but splitting
    // the x coordinate eventually separates every candidate at its period.
    const Json options={{"section",{"0","1","0"}},{"offset","0"},
        {"lower",{"0","0","1"}},{"upper",{"4","1/100","2"}},
        {"segments",2},{"pieces",4},{"max_boxes",63},{"max_depth",8}};
    ScalarContext empty;
    const auto excluded=searchOrbit(empty,{"1","0","0"},options);
    require(excluded.at("coverage_complete")==1&&excluded.at("root_count")==0&&
        excluded.at("excluded_boxes").get<int>()>1&&excluded.at("boxes_examined").get<int>()>1,
        "The global search must classify an entire nontrivial domain by subdivision.");
    auto limitedOptions=options;
    limitedOptions["max_steps"]=1;
    ScalarContext limited;
    const auto open=searchOrbit(limited,{"1","0","0"},limitedOptions);
    require(open.at("coverage_complete")==0&&open.at("unresolved_boxes")==1&&
        open.at("data").at("unresolved").front().at("box")==open.at("data").at("search_box")&&
        open.at("data").at("unresolved").front().at("reason")=="step_budget_exhausted",
        "A small budget must retain the entire unverified search domain.");
}

Json scanRegion(ScalarContext& context,const Json& field,Json extra=Json::object()) {
    Json request={{"variables",{"x","y","z"}},{"entries",field},
        {"lower",{"-1","-1","-1"}},{"upper",{"1","1","1"}},
        {"period",{"1/10","10"}},{"bits",128},{"max_steps",8192}};
    if(extra.contains("seed")) {
        request.erase("lower");
        request.erase("upper");
        request.erase("period");
    }
    request.update(extra);
    return executeFlint(context,request,"scan_spatial_orbits").value();
}

void automaticRegionCoverage() {
    ScalarContext contracting;
    const auto absent=scanRegion(contracting,{"-x","-2*y","-3*z"});
    require(absent.at("coverage_complete")==1&&absent.at("orbit_excluded")==1&&
        absent.at("sections_generated")==0&&
        absent.at("data").at("leaves").front().at("classification")=="strict_jacobian_contraction",
        "An entire contracting 3D region should exclude nonconstant periodic trajectories.");

    ScalarContext shortPeriod;
    const auto tooShort=scanRegion(shortPeriod,{"-y","x","0"},{{"period",{"1/2","2"}}});
    require(tooShort.at("coverage_complete")==1&&tooShort.at("orbit_excluded")==1&&
        tooShort.at("data").at("leaves").front().at("classification")=="wirtinger_short_period_bound",
        "The short-period test should exclude cycles below an analytic rotating-field period.");

    ScalarContext wide;
    const auto limited=scanRegion(wide,{"-y","x","-z"},
        {{"period",{"6","7"}},{"region_depth",1},{"max_steps",1}});
    require(limited.at("coverage_complete")==0&&limited.at("orbit_excluded")==0&&
        limited.at("sections_generated")==1&&limited.at("sections_complete")==0&&
        limited.at("unresolved_region_boxes")==2&&
        limited.at("data").at("sections").front().at("unresolved").size()==1,
        "A budget-limited region with real cycles must retain its open leaves and section domain.");
}

void automaticSectionsAndIdentity() {
    ScalarContext context;
    const Json orbitField={"x*(1-x^2-y^2)/8-y","y*(1-x^2-y^2)/8+x","x^2-y^2-4*x*y-z"};
    const auto report=scanRegion(context,orbitField,{{"lower",{"99999999/100000000","-1/1000000","99999999/100000000"}},
        {"upper",{"100000002/100000000","1/1000000","100000002/100000000"}},
        {"period",{"628318530/100000000","628318533/100000000"}},
        {"region_depth",2},{"initial_depth",2},{"section_boxes",1},{"pieces",12},{"least_period_pieces",48}});
    if(report.at("root_count")!=3||report.at("same_orbit_pairs")!=3)std::cerr<<report.at("data").dump(2)<<'\n';
    require(report.at("sections_generated")==3&&report.at("sections_complete")==3&&
        report.at("coverage_complete")==1&&report.at("root_count")==3&&report.at("least_period_verified_count")==3,
        "Automatically cut regional sections failed to find all three certified crossings.");
    require(report.at("same_orbit_pairs")==3&&report.at("unresolved_identity_pairs")==0&&
        report.at("outside_returns")==3&&report.at("orbit_excluded")==1,
        "The certified bridges should match identical orbits and reject their regional containment.");
    const auto& evidence=report.at("data").at("identity_relations").front().at("evidence");
    require(evidence.at("start_sign")!=evidence.at("end_sign")&&evidence.at("crossing_tube").size()==3,
        "A claimed identity omitted the validated crossing evidence.");
}

void automaticWideProbe() {
    ScalarContext context;
    const Json field={"x*(1-x^2-y^2)/8-y","y*(1-x^2-y^2)/8+x","x^2-y^2-4*x*y-z"};
    const auto answer=scanRegion(context,field,{{"lower",{"-9/8","-9/8","-9/8"}},
        {"upper",{"9/8","9/8","9/8"}},{"period",{"627/100","63/10"}},
        {"region_depth",1},{"section_boxes",1},{"section_depth",0},{"probe_budget",1},
        {"probe_radius","1/50000000"},{"pieces",12},{"least_period_pieces",48}});
    if(answer.at("contained_returns")!=1)std::cerr<<answer.at("data").dump(2)<<'\n';
    require(answer.at("probes_attempted")==1&&answer.at("probes_certified")==1&&
        answer.at("contained_returns")==1&&answer.at("least_period_verified_count")==1&&
        answer.at("coverage_complete")==0&&answer.at("orbit_excluded")==0,
        "A wide automatic probe did not certify an orbit contained in an otherwise unresolved region.");
    require(answer.at("data").at("probe_settings")==Json{{"budget",1},{"rk_pieces",384},{"radius","1/50000000"}},
        "The higher-dimensional defaults changed the existing three-state probe settings.");
    const auto& root=answer.at("data").at("probes").front().at("certificate");
    const auto period=2*std::numbers::pi;
    require(root.at("period_lower").get<double>()<=period&&root.at("period_upper").get<double>()>=period,
        "The discovered orbit did not contain its independently calculated analytic period.");
}

void sixStateDiscoveryAndProof() {
    const Json variables={"x","y","z","w","u","v"};
    auto coupled=coupledField;
    coupled[0]=coupled[0].get<std::string>()+"+w/64+u/128+v/256";
    coupled.push_back("-w/2");
    coupled.push_back("w/16-u/3");
    coupled.push_back("u/16-v/4");
    ScalarContext local;
    const auto root=findOrbit(local,{{"variables",variables},{"entries",coupled},
        {"section",{"0","64","1","0","0","0"}},{"node_radius","1/5000"},
        {"lower",{"9998/10000","9998/10000","-1/5000","-1/5000","-1/5000","62831/10000"}},
        {"upper",{"10002/10000","10002/10000","1/5000","1/5000","1/5000","62833/10000"}},
        {"least_period",1},{"least_period_pieces",48}});
    if(root.at("orbit_exists")!=1)std::cerr<<root.dump(2)<<'\n';
    const double period=2*std::numbers::pi;
    require(root.at("state_count")==6&&root.at("orbit_exists")==1&&root.at("least_period_verified")==1&&
        root.at("data").at("shooting_enclosure").size()==48&&
        root.at("period_lower").get<double>()<=period&&root.at("period_upper").get<double>()>=period,
        "Six-state nonradial shooting failed to certify the orbit, its enclosure or its least period.");

    ScalarContext regional;
    const Json wideField={"x*(1-x^2-y^2)/8-y+w/64","y*(1-x^2-y^2)/8+x",
        "x^2-y^2-4*x*y-z","-w/2+u/16","-u/3+v/16","-v/4"};
    const auto numerical=scanRegion(regional,wideField,
        {{"variables",variables},{"lower",{"-9/8","-9/8","-9/8","-9/8","-9/8","-9/8"}},
         {"upper",{"9/8","9/8","9/8","9/8","9/8","9/8"}},{"period",{"627/100","63/10"}},
         {"region_depth",1},{"section_boxes",1},{"section_depth",0},{"probe_budget",1},
         {"pieces",12},{"least_period_pieces",48}});
    if(numerical.at("probes_certified")!=1||numerical.at("contained_returns")!=1)
        std::cerr<<numerical.at("data").dump(2)<<'\n';
    require(numerical.at("data").at("probe_settings")==Json{{"budget",1},{"rk_pieces",96},{"radius","1/500000"}},
        "A higher-dimensional scan did not record its dimension-aware probe defaults.");
    require(numerical.at("state_count")==6&&numerical.at("probes_certified")==1&&
        numerical.at("contained_returns")==1&&numerical.at("least_period_verified_count")==1&&
        numerical.at("coverage_complete")==0&&numerical.at("orbit_excluded")==0,
        "A six-state wide-region probe failed to validate its contained orbit independently of coverage.");

    const auto geometry=Json{{"variables",variables},{"lower",{"-1","-1","-1","-1","-1","-1"}},
        {"upper",{"1","1","1","1","1","1"}},{"region_depth",0}};
    const Json damped={"y","-x-x^3-y","-(1+x^2)*z","-w","-u","-v"};
    ScalarContext standard;
    const auto without=scanRegion(standard,damped,geometry);
    require(without.at("coverage_complete")==0&&without.at("orbit_excluded")==0,
        "The energy benchmark should require a certificate beyond the ordinary interval exclusion tests.");
    auto withProof=geometry;
    withProof["lyapunov"]={{"observable","x^2/2+x^4/4+y^2/2+z^2/2+w^2/2+u^2/2+v^2/2"}};
    ScalarContext exact;
    const auto excluded=scanRegion(exact,damped,withProof);
    require(excluded.at("orbit_excluded")==1&&excluded.at("coverage_complete")==1&&
        excluded.at("lyapunov_exclusion_proved")==1&&excluded.at("steps_attempted")==0&&
        excluded.at("sections_generated")==0&&excluded.at("verification")=="algebraic_certificate_verified"&&
        excluded.at("data").at("leaves").front().at("classification")=="exact_weak_lyapunov"&&
        excluded.at("data").at("lyapunov_exclusion").at("proof_report").at("domain")=="closed_box",
        "The scan failed to preserve an exact full-region exclusion or incurred unnecessary shooting work.");

    auto forced=withProof;
    forced.update({{"region_depth",1},{"initial_depth",1},{"max_steps",1}});
    ScalarContext passing;
    const auto unclassifiedReturns=scanRegion(passing,damped,forced);
    require(unclassifiedReturns.at("coverage_complete")==0&&unclassifiedReturns.at("orbit_excluded")==1&&
        unclassifiedReturns.at("sections_generated")==1&&unclassifiedReturns.at("sections_complete")==0,
        "Unresolved passing returns erased an independent exact containment exclusion.");

    auto guardedField=damped;
    guardedField[0]="(x/x)*y";
    ScalarContext guarded;
    const auto guardedResult=scanRegion(guarded,guardedField,withProof);
    require(guardedResult.at("orbit_excluded")==0&&
        guardedResult.at("data").at("lyapunov_exclusion").at("outcome")=="field_has_source_guards",
        "The optional exact exclusion silently discarded a canceled source pole.");

    ScalarContext center;
    withProof["lyapunov"]={{"observable","(x^2+y^2+z^2+w^2+u^2+v^2)/2"}};
    const auto open=scanRegion(center,{"-y","x","-z","-w","-u","-v"},withProof);
    require(open.at("orbit_excluded")==0&&open.at("lyapunov_exclusion_proved")==0&&
        open.at("data").at("lyapunov_exclusion").at("sign_certificate_verified")==1,
        "An exact weak sign was promoted to a false exclusion of a rotating plane.");
}

double dyadicAsDouble(const Json& endpoint) {
    return std::ldexp(std::stod(endpoint.at("mantissa").get<std::string>()),
                      std::stoi(endpoint.at("exponent2").get<std::string>()));
}

void automaticPlanarAndSpatialWindows() {
    const Json planar={"x*(1-x^2-y^2)/8-y","y*(1-x^2-y^2)/8+x"};
    const auto options=Json{{"variables",{"x","y"}},{"seed",{"1","0"}},{"horizon","8"},{"pilot_steps",512},
        {"region_depth",0},{"section_boxes",1},{"pieces",12},{"least_period_pieces",48},
        {"probe_radius","1/1000000"},{"probe_rk_pieces",768},{"probe_budget",1},{"return_linearization",1}};
    ScalarContext context;
    const auto plan=scanRegion(context,planar,options);
    if(plan.at("probes_certified")!=1)std::cerr<<plan.at("data").dump(2)<<'\n';
    require(plan.at("automatic_region_proposed")==1&&plan.at("state_count")==2&&plan.at("sections_generated")==1&&
            plan.at("probes_certified")==1&&plan.at("contained_returns")==1&&plan.at("least_period_verified_count")==1,
            "Automatic planar state/period windows did not lead to a certified contained least-period orbit.");
    require(plan.at("coverage_complete")==0&&plan.at("orbit_excluded")==0&&
            plan.at("data").at("automatic_window").at("kind")=="numerical_proposal_checked_by_validated_scan",
            "The planar pilot was promoted to global or complete region coverage.");

    const auto& derivative=plan.at("data").at("probes").at(0).at("certificate").at("return_map");
    const auto& multiplier=derivative.at("section_derivative").at(0);
    const auto exactMultiplier=std::exp(-std::numbers::pi/2);
    require(plan.at("return_map_verified_count")==1&&derivative.at("scope")=="first_local_return"&&
            derivative.at("strict_contraction")==true&&dyadicAsDouble(multiplier[0])<exactMultiplier&&
            exactMultiplier<dyadicAsDouble(multiplier[1]),
            "The validated local Poincare derivative missed the analytic attracting multiplier.");

    auto spatial=options;
    spatial["variables"]={"x","y","z"};
    spatial["seed"]={"1","0","0"};
    ScalarContext coupled;
    const auto lifted=scanRegion(coupled,{planar[0],planar[1],"-z"},spatial);
    if(lifted.at("probes_certified")!=1)std::cerr<<lifted.at("data").dump(2)<<'\n';
    require(lifted.at("automatic_region_proposed")==1&&lifted.at("state_count")==3&&
            lifted.at("probes_certified")==1&&lifted.at("contained_returns")==1,
            "Automatic state/period window generation did not extend to a spatial attracting cycle.");

    ScalarContext drift;
    const auto none=scanRegion(drift,{"1","0"},options);
    require(none.at("automatic_region_proposed")==0&&none.at("coverage_complete")==0&&
            none.at("orbit_excluded")==0&&none.at("pilot_status")=="pilot_no_same_direction_return",
            "Failure to find a numerical return was incorrectly promoted to regional exclusion.");

    auto budget=options;
    budget["max_steps"]=1;
    ScalarContext limited;
    const auto partial=scanRegion(limited,planar,budget);
    require(partial.at("automatic_region_proposed")==1&&partial.at("root_count")==0&&partial.at("coverage_complete")==0,
            "A numerical pilot without enough validated slabs claimed a periodic trajectory.");
}

void refusals() {
    ScalarContext tangent;
    const auto nontransverse=findOrbit(tangent,{{"section",{"1","0","0"}},{"offset","1"},{"return_linearization",1},
        {"lower",{"-1/10000","9998/10000","62831/10000"}},
        {"upper",{"1/10000","10002/10000","62833/10000"}}});
    require(nontransverse.at("orbit_exists")==0&&nontransverse.at("section_transverse")==0&&
        nontransverse.at("outcome")=="section_transversality_unproved"&&
        nontransverse.at("return_map_verified")==0&&nontransverse.at("return_map_status")=="unresolved"&&
        nontransverse.at("data").at("return_map").at("reason")=="section_transversality_unproved",
        "A tangent seed must not certify nonstationarity or a return-map derivative.");
    ScalarContext budget;
    const auto limited=findOrbit(budget,{{"max_steps",1}});
    require(limited.at("orbit_exists")==0&&limited.at("steps_attempted")==1&&
        limited.at("outcome")=="step_budget_exhausted",
        "The proof must honor the shared slab budget.");
    ScalarContext wrongPeriod;
    const auto outside=findOrbit(wrongPeriod,{{"lower",{"9998/10000","9998/10000","625/100"}},
        {"upper",{"10002/10000","10002/10000","626/100"}}});
    require(outside.at("orbit_exists")==0&&outside.at("verification")=="unresolved",
        "A seed missing the true period must not produce a false certificate.");
    ScalarContext conditionalGeometry;
    bool rejected=false;
    try {(void)findOrbit(conditionalGeometry,{{"offset","q/q"}});}
    catch(const Error& error){rejected=error.status==1;}
    require(rejected,"A parameter-dependent section offset must not become a silent constant.");
    ScalarContext stopped(false,[](std::size_t){throw Error(6,"cancelled");});
    bool cancelled=false;
    try {(void)findOrbit(stopped);} catch(const Error& error){cancelled=error.status==6;}
    require(cancelled,"Spatial shooting must support cooperative cancellation.");
}

} // namespace

int main() {
    try {
        coupledDiscovery();
        fourStateDiscovery();
        boundedCoverageAndLeastPeriod();
        automaticRegionCoverage();
        automaticSectionsAndIdentity();
        automaticWideProbe();
        sixStateDiscoveryAndProof();
        automaticPlanarAndSpatialWindows();
        refusals();
        std::cout<<"Validated spatial periodic orbit discovery tests passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
