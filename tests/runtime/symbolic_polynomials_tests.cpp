#include "symbolic_polynomials.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executePolynomials;

namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

json run(ScalarContext& c, const std::string& action, json entries,
         json variables = {"x"}, json options = json::object()) {
    options["entries"] = std::move(entries);
    options["variables"] = std::move(variables);
    const auto result = executePolynomials(c, options, action);
    check(result.has_value(), "operation is missing");
    check(result->at("execution") == "completed", "operation is incomplete");
    check(result->at("representation") == "exact_expression", "operation lost exactness");
    return *result;
}

std::string stringAt(const json& value) { return value.get<std::string>(); }

bool equal(ScalarContext& c, const json& actual, const char* expected) {
    return c.isZero(c.expand(c.sub(c.parse(stringAt(actual)), c.parse(expected))));
}

template<class F>
void rejects(F function, int status) {
    try { function(); }
    catch (const Error& error) {
        if (error.status == status) return;
        throw;
    }
    throw std::runtime_error("expected rejection did not occur");
}

void testAnalyticDaeLifting() {
    ScalarContext context(false, [](std::size_t){});
    const auto call=[&](json residuals,json variables,json options) {
        ScalarContext local;
        return run(local,"dae_analytic_lift",std::move(residuals),std::move(variables),std::move(options));
    };
    const auto cusp=call({"v^2-x"},{"x","v"},{{"jet_columns",2},{"initial_jet",{"0","0"}}});
    check(cusp.at("outcome")=="verified"&&cusp.at("source_jet_rank")==0&&cusp.at("unique_in_chart")==1&&
          cusp.at("chart_method")=="automatic_state_graph_with_removable_pivot"&&
          equal(context,cusp.at("entries").at(0),"v*v")&&equal(context,cusp.at("chart_rates").at(0),"1/2"),
          "A rank-changing scalar analytic lift and its removable pivot were not verified.");
    const auto regular=call({"v-1/(2)*x"},{"x","v"},{{"jet_columns",2},{"initial_jet",{"2","1"}}});
    check(regular.at("outcome")=="verified"&&regular.at("source_jet_rank")==1&&
          regular.at("chart_method")=="automatic_velocity_graph","A regular velocity graph was misclassified.");
    const auto miss=call({"v^2-x"},{"x","v"},{{"jet_columns",2},{"initial_jet",{"1","0"}}});
    check(miss.at("outcome")=="initial_jet_mismatch","An inconsistent source jet was accepted.");
    const auto singular=call({"v^2-x"},{"x","v"},{{"jet_columns",2},{"chart",{"q","w"}},
        {"initial",{"0","0"}},{"rates",{"1"}},{"embedding",{"q"}},{"constraints",{"w*w-q"}}});
    check(singular.at("outcome")=="chart_jacobian_singular","A singular chart Jacobian was accepted.");
#ifdef PENTA_HAVE_FLINT
    const auto implicit=call({"(u-y)^2","(y^2-x-1)^2","(a-v)^2"},{"x","u","a","y","v","b"},
        {{"jet_columns",3},{"chart",{"q","w"}},{"initial",{"0","1"}},{"rates",{"w"}},
         {"embedding",{"q","w"}},{"constraints",{"w*w-q-1"}},{"initial_jet",{"0","1","1/2","1","1/2","0"}}});
    check(implicit.at("outcome")=="verified"&&implicit.at("jet_order")==2&&implicit.at("source_jet_singular")==1&&
          equal(context,implicit.at("determinant_at_anchor"),"2"),"An implicit higher-jet analytic chart was not verified.");
    const auto localized=call({"x"},{"x","v"},{{"jet_columns",2},{"chart",{"q","w"}},
        {"initial",{"0","0"}},{"rates",{"1"}},{"embedding",{"w-q"}},{"constraints",{"(w-q)*(q+1)"}}});
    check(localized.at("outcome")=="verified"&&localized.at("chart_certificate").at("localized")==true,
          "A regular implicit branch did not retain the exact local membership certificate.");
    const auto clocked=call({"(v-t)^2"},{"x","v"},{{"jet_columns",2},{"chart",{"q"}},
        {"initial",{"2"}},{"rates",{"t"}},{"embedding",{"q"}},{"time","t"},{"time_initial","3"},
        {"initial_jet",{"2","3"}}});
    check(clocked.at("outcome")=="verified"&&equal(context,clocked.at("initial_jet").at(1),"3"),
          "A clocked analytic lift lost the selected clock origin.");
#endif
}


void testAffineLinearOrbitClasses() {
    const std::string action="classify_affine_linear_orbits";
    ScalarContext drift;
    const auto impossible=run(drift,action,{"-y","x","1"},{"x","y","z"});
    check(impossible.at("orbit_excluded")==1&&impossible.at("coverage_complete")==1&&
          impossible.at("equilibrium_exists")==0&&impossible.at("outcome")=="no_equilibrium",
          "A constant drift obstructing an affine equilibrium was missed.");
    const auto& witness=impossible.at("proof_report").at("equilibria");
    check(equal(drift,witness.at("left_witness_residual"),"-1")&&
          witness.at("left_witness").at("entries")==json({"0","0","1"}),
          "The no-equilibrium report omitted its exact inconsistency witness.");

    ScalarContext resonant;
    json frequencies;
    try {
        frequencies=run(resonant,action,{"-y","x-1","-2*v","2*u","-2*q","p"},
            {"x","y","u","v","p","q"});
    } catch(const Error& error) {
        if(error.status==4&&std::string(error.what()).find("optional native FLINT")!=std::string::npos)return;
        throw;
    }
    check(frequencies.at("equilibrium").at("entries")==json({"1","0","0","0","0","0"})&&
          frequencies.at("frequency_count")==3&&frequencies.at("resonance_class_count")==2&&
          frequencies.at("periodic_support_count")==4,
          "Exact affine shift or rational/irrational resonance separation failed.");
    const auto& classes=frequencies.at("proof_report").at("resonance_classes");
    const auto pair=std::find_if(classes.begin(),classes.end(),[](const auto& item){return item.at("members").size()==2;});
    check(pair!=classes.end()&&pair->at("supports").size()==3&&
          pair->at("supports").back().at("active_modes").size()==2,
          "The exact resonance report omitted the joint support.");
    const auto& rows=frequencies.at("proof_report").at("modes");
    const auto& joint=pair->at("supports").back();
    const auto& base=rows.at(joint.at("reference_mode").get<std::size_t>()-1);
    const auto multiplier=boost::multiprecision::cpp_rational(joint.at("least_period_pi_multiplier").get<std::string>());
    const auto square=boost::multiprecision::cpp_rational(base.at("exact_squared_frequency").get<std::string>());
    check(multiplier*multiplier==4*square,"The coupled harmonic support lost its exact least period 2*pi.");

    // The two roots of s^2-3*s+1 have an irrational squared ratio. The
    // second block has precisely four times each squared frequency.
    ScalarContext algebraic;
    const auto scaled=run(algebraic,action,{"v","-u-3*v","x","y","2*b","-2*a-6*b","2*p","2*q"},
        {"x","y","u","v","p","q","a","b"});
    check(scaled.at("frequency_count")==4&&scaled.at("resonance_class_count")==2&&
          scaled.at("periodic_support_count")==6,
          "The two scaled algebraic root pairs were not grouped exactly.");
    const auto& modes=scaled.at("proof_report").at("modes");
    for(const auto& group:scaled.at("proof_report").at("resonance_classes")) {
        const auto& members=group.at("members");
        check(members.size()==2&&group.at("supports").size()==3,
              "A scaled irreducible factor did not reproduce the two corresponding oscillator modes.");
        const auto& left=modes.at(members.at(0).at("mode").get<std::size_t>()-1);
        const auto& right=modes.at(members.at(1).at("mode").get<std::size_t>()-1);
        const auto ratio=members.at(1).at("angular_ratio_to_reference");
        check(left.at("factor")!=right.at("factor")&&left.at("positive_root")==right.at("positive_root")&&
              !left.contains("exact_squared_frequency")&&(ratio=="2"||ratio=="1/2"),
              "A conjugate root or irrational algebraic resonance was classified incorrectly.");
    }

    ScalarContext defective;
    const auto jordan=run(defective,action,{"-y+u","x+v","-v","u"},{"x","y","u","v"});
    const auto& oscillator=jordan.at("proof_report").at("modes").front();
    check(jordan.at("frequency_count")==1&&oscillator.at("geometric_dimension")==2&&
          oscillator.at("generalized_dimension")==2,
          "The classifier accepted nonperiodic generalized Jordan modes.");

    ScalarContext nilpotent;
    const auto stable=run(nilpotent,action,{"y","0"},{"x","y"});
    check(stable.at("equilibrium_dimension")==1&&stable.at("frequency_count")==0&&stable.at("orbit_excluded")==1,
          "A generalized zero mode was mistaken for an equilibrium or periodic state.");
    ScalarContext guarded;
    rejects([&]{run(guarded,action,{"(x/x)*(-y)","x"},{"x","y"});},1);
}

void testGlobalRadialOrbits() {
    ScalarContext c;
    const std::string law="(x^2+y^2)*(x^2+y^2-1)^2*(x^2+y^2-4)*(x^2+y^2+1)";
    const auto all=run(c,"classify_radial_orbits",
        {"x*("+law+")+2*y","y*("+law+")-2*x",
         "-z+x^2-y^2+8*x*y","w+z-3*x+y-x^2+y^2"},{"x","y","z","w"});
    check(all.at("coverage_complete")==1&&all.at("coverage")=="all_real_states_and_periods"&&
          all.at("orbit_count")==2&&all.at("period_over_pi")=="1"&&all.at("angular_rate")=="-2"&&
          all.at("least_period_verified")==1,"All-space radial classification or exact least period failed.");
    check(equal(c,all.at("entries").at(0),"x^2-y^2")&&equal(c,all.at("entries").at(1),"x+y"),
          "The triangular lift failed to recover its rotation graph.");
    const auto& isolated=all.at("radius_roots");
    check(isolated.at(0).at("multiplicity")==2&&isolated.at(1).at("multiplicity")==1&&
          boost::multiprecision::cpp_rational(isolated.at(0).at("left").get<std::string>())<1&&
          boost::multiprecision::cpp_rational(isolated.at(0).at("right").get<std::string>())>1&&
          boost::multiprecision::cpp_rational(isolated.at(1).at("left").get<std::string>())<4&&
          boost::multiprecision::cpp_rational(isolated.at(1).at("right").get<std::string>())>4&&
          isolated.at(0).at("radial_inward_left")==false&&isolated.at(0).at("radial_inward_right")==true&&
          all.at("sturm_variations").at("axis_multiplicity")==1,
          "The positive radial roots lost multiplicities, sign diagnostics or their exact brackets.");
    const auto center=run(c,"classify_radial_orbits",{"-y","x","-z+x^2-y^2-4*x*y"},{"x","y","z"});
    check(center.at("coverage_complete")==1&&center.at("continuum")==1&&center.at("orbit_count")==-1&&
          center.at("radius_roots").empty()&&center.at("period_over_pi")=="2",
          "The continuum of centered periodic orbits was not certified.");
    const auto empty=run(c,"classify_radial_orbits",{"x*(x^2+y^2+1)-y","y*(x^2+y^2+1)+x","-z+x"},{"x","y","z"});
    check(empty.at("orbit_excluded")==1&&empty.at("coverage_complete")==1&&empty.at("orbit_count")==0,
          "A radial field with no positive stationary radius must exclude all periodic orbits.");
    const auto stationary=run(c,"classify_radial_orbits",{"x*(x^2+y^2-1)","y*(x^2+y^2-1)","-z+x"},{"x","y","z"});
    check(stationary.at("orbit_excluded")==1&&stationary.at("angular_rate")=="0",
          "Equilibrium circles of a zero-angular-velocity field were misreported as periodic.");
    const auto tiny=run(c,"classify_radial_orbits",
        {"x*(x^2+y^2-1/35184372088832)-y","y*(x^2+y^2-1/35184372088832)+x","-z"},{"x","y","z"});
    check(tiny.at("orbit_count")==1&&tiny.at("radius_squared_intervals").at("entries").at(0)=="0",
          "A strictly positive root inside the axis-straddling enclosure was missed.");
    const json denseField={"-y","x","-z-2*w-4*x*y+x^2-y^2+2*x+2*y","2*z-w+2*x-2*x^2+2*y^2"};
    const auto mixed=run(c,"classify_radial_orbits",denseField,{"x","y","z","w"});
    check(mixed.at("coverage_complete")==1&&mixed.at("transverse_hyperbolicity_verified")==1&&
          mixed.at("continuum")==1&&equal(c,mixed.at("entries").at(0),"x^2-y^2")&&
          equal(c,mixed.at("entries").at(1),"x+y"),
          "A stable dense lift with nonreal eigenvalues lost its exhaustive graph certificate.");
    const auto saddle=run(c,"classify_radial_orbits",
        {"x*(x^2+y^2-1)-y","y*(x^2+y^2-1)+x","w","z"},{"x","y","z","w"});
    check(saddle.at("coverage_complete")==1&&saddle.at("orbit_count")==1&&
          saddle.at("transverse_spectrum").at("negative_common_roots")==0,
          "A real positive common squared eigenvalue is not an imaginary-axis eigenvalue.");
    const auto resonant=run(c,"classify_radial_orbits",{"-y","x","-2*w","2*z"},{"x","y","z","w"});
    check(resonant.at("coverage_complete")==0&&resonant.at("orbit_count")==-2&&
          resonant.at("transverse_spectrum").at("negative_common_roots")==1,
          "An imaginary transverse pair was accepted as hyperbolic.");

    const std::string q="(x+z^2)", radius="("+q+"^2+y^2)", h="("+radius+"-1)*("+radius+"-4)";
    const auto liftZ="-z-2*w-4*"+q+"*y+"+q+"^2-y^2+2*"+q+"+2*y";
    const json rawField={q+"*"+h+"-y-2*z*("+liftZ+")","y*"+h+"+"+q,liftZ,
                         "2*z-w+2*"+q+"-2*"+q+"^2+2*y^2"};
    json chart={{"chart",{"x+z^2","y","z","w"}},{"inverse",{"x-z^2","y","z","w"}}};
    const auto conjugated=run(c,"classify_radial_orbits",rawField,{"x","y","z","w"},chart);
    const auto embedding=conjugated.at("orbit_embedding").at("entries");
    check(conjugated.at("chart_verified")==1&&conjugated.at("coverage_complete")==1&&
          conjugated.at("orbit_count")==2&&conjugated.at("least_period_verified")==1&&
          conjugated.at("period_over_pi")=="2"&&equal(c,embedding.at(0),"x-(x^2-y^2)^2")&&
          equal(c,embedding.at(1),"y")&&equal(c,embedding.at(2),"x^2-y^2")&&equal(c,embedding.at(3),"x+y"),
          "The verified nonlinear chart did not preserve exact least periods or the original-coordinate embedding.");
    chart["inverse"][0]="x-z";
    const auto wrongInverse=run(c,"classify_radial_orbits",rawField,{"x","y","z","w"},chart);
    check(wrongInverse.at("chart_verified")==0&&wrongInverse.at("coverage_complete")==0,
          "A false chart inverse was accepted.");
    chart.erase("chart");
    rejects([&]{(void)run(c,"classify_radial_orbits",rawField,{"x","y","z","w"},chart);},1);
    const auto offClass=run(c,"classify_radial_orbits",{"-y+z","x","-z"},{"x","y","z"});
    const auto singular=run(c,"classify_radial_orbits",{"-y","x","x^2-y^2"},{"x","y","z"});
    check(offClass.at("coverage_complete")==0&&singular.at("coverage_complete")==0&&
          offClass.at("orbit_count")==-2&&singular.at("orbit_count")==-2,
          "An unsupported coupling or a singular lift was mistaken for a globally classified field.");
    ScalarContext guarded;
    rejects([&]{(void)run(guarded,"classify_radial_orbits",{"-y*(x/x)","x","-z"},{"x","y","z"});},1);
    ScalarContext canceled(false,[](std::size_t){throw Error(6,"cancelled by test host");});
    rejects([&]{(void)run(canceled,"classify_radial_orbits",{"-y","x","-z"},{"x","y","z"});},6);
}

void testPeriodicLyapunovExclusion() {
    const json xyz={"x","y","z"};
    ScalarContext global;
    const auto damped=run(global,"exclude_periodic_lyapunov",{"y","-x-x^3-y","-(1+x^2)*z"},xyz,
        {{"observable","x^2/2+x^4/4+y^2/2+z^2/2"}});
    check(damped.at("orbit_excluded")==1&&damped.at("sign_certificate_verified")==1&&
          damped.at("prolongation_rounds")>=1&&damped.at("proof_report").at("domain")=="all_real_states",
          "The exact global weak-drift certificate failed for a nonradial spatial oscillator.");
    check(equal(global,damped.at("entries").at(1),"-y^2-z^2-x^2*z^2"),
          "The energy drift changed before zero-set prolongation.");
    const auto& globalProof=damped.at("proof_report");
    const auto& generators=globalProof.at("zero_drift_generators");
    const auto& memberships=globalProof.at("field_membership");
    for(std::size_t i=0;i<memberships.size();++i) {
        check(memberships.at(i).at("method")=="direct","Expected a direct zero-drift field proof.");
        auto sum=global.parse("0");
        for(std::size_t j=0;j<generators.size();++j)
            sum=global.add(sum,global.mul(global.parse(stringAt(generators.at(j))),
                           global.parse(stringAt(memberships.at(i).at("quotients").at(j)))));
        check(global.isZero(global.expand(global.sub(sum,global.parse(stringAt(globalProof.at("field").at(i)))))),
              "A direct membership identity could not be reconstructed.");
    }

    ScalarContext regional;
    const auto bounded=run(regional,"exclude_periodic_lyapunov",{"y","-x-(1-x^2)*y","-z"},xyz,
        {{"observable","(x^2+y^2+z^2)/2"},{"lower",{"-1","-2","-2"}},{"upper",{"1","2","2"}},
         {"squares",{{"1","1","y"},{"1","0","z"}}},{"max_rounds",6}});
    check(bounded.at("orbit_excluded")==1&&bounded.at("proof_report").at("domain")=="closed_box"&&
          equal(regional,bounded.at("proof_report").at("zero_drift_generators").at(0),"(1-x^2)*y"),
          "Box-weighted signs lost a boundary factor or failed to certify the closed box.");

    ScalarContext boundary;
    const auto cycles=run(boundary,"exclude_periodic_lyapunov",{"-y","x","-z*(1-z)"},xyz,
        {{"observable","z"},{"lower",{"-2","-2","0"}},{"upper",{"2","2","1"}},{"squares",{{"1","3","1"}}}});
    check(cycles.at("sign_certificate_verified")==1&&cycles.at("orbit_excluded")==0&&
          cycles.at("coverage")=="unresolved_cases_remain","A boundary cycle was incorrectly excluded.");

    ScalarContext radical;
    const auto nonreduced=run(radical,"exclude_periodic_lyapunov",{"0","-x"},{"x","y"},
        {{"observable","x^3*y"},{"max_rounds",0}});
    const auto& nonreducedProof=nonreduced.at("proof_report");
    const auto& unit=nonreducedProof.at("field_membership").at(1);
    check(nonreduced.at("orbit_excluded")==1&&nonreduced.at("prolongation_rounds")==0&&
          unit.at("method")=="rabinowitsch","Exact radical membership failed for a nonreduced zero-drift constraint.");
    check(nonreducedProof.at("zero_drift_generators").size()==1&&unit.at("quotients").size()==2,
          "The radical proof omitted an inverse-constraint coefficient.");
    const auto& unitQuotients=unit.at("quotients");
    const auto unitCombination=radical.add(
        radical.mul(radical.parse(stringAt(nonreducedProof.at("zero_drift_generators").at(0))),
                    radical.parse(stringAt(unitQuotients.at(0)))),
        radical.mul(radical.parse(stringAt(unit.at("inverse_constraint"))),
                    radical.parse(stringAt(unitQuotients.at(1)))));
    check(radical.isZero(radical.expand(radical.sub(unitCombination,radical.parse("1")))),
          "The exact radical unit identity could not be reconstructed.");

    ScalarContext center;
    const auto signFailure=run(center,"exclude_periodic_lyapunov",{"-y","x"},{"x","y"},
        {{"observable","x"}});
    check(signFailure.at("outcome")=="sign_identity_not_verified"&&signFailure.at("orbit_excluded")==0,
          "Mixed-sign drift was incorrectly accepted.");
    const auto invariant=run(center,"exclude_periodic_lyapunov",{"-y","x"},{"x","y"},
        {{"observable","x^2+y^2"}});
    check(invariant.at("sign_certificate_verified")==1&&invariant.at("orbit_excluded")==0,
          "Constant energy on a center was incorrectly used to exclude its periodic orbits.");
    const auto increasing=run(center,"exclude_periodic_lyapunov",{"-x"},{"x"},
        {{"observable","-x^2"},{"sign",1}});
    check(increasing.at("orbit_excluded")==1,"A nondecreasing observable failed sign verification.");

    ScalarContext guarded;
    rejects([&] {run(guarded,"exclude_periodic_lyapunov",{"-x*(x/x)"},{"x"},{{"observable","x^2"}});},1);
}

void testVariableRateRadialOrbits() {
    using Exact=boost::multiprecision::cpp_rational;
    const std::string s="(x^2+y^2)",h="("+s+"-1)*("+s+"-4)*("+s+"-9)",w="("+s+"-4)";
    ScalarContext c;
    const auto isolated=run(c,"classify_radial_orbits",
        {"x*"+h+"-y*"+w,"y*"+h+"+x*"+w,"-z+x"},{"x","y","z"});
    const auto& periods=isolated.at("period_over_pi_intervals").at("entries");
    const auto enclose=[&](std::size_t i,const Exact& expected) {
        return Exact(stringAt(periods.at(2*i)))<=expected&&Exact(stringAt(periods.at(2*i+1)))>=expected&&
            Exact(stringAt(periods.at(2*i+1)))-Exact(stringAt(periods.at(2*i)))<Exact(1)/10000;
    };
    check(isolated.at("coverage_complete")==1&&isolated.at("orbit_count")==2&&
          isolated.at("stationary_radius_roots").size()==1&&isolated.at("period_over_pi")==""&&
          isolated.at("least_period_verified")==1&&enclose(0,Exact(2)/3)&&enclose(1,Exact(2)/5)&&
          isolated.at("radius_roots").at(0).at("angular_sign")==-1&&
          isolated.at("radius_roots").at(1).at("angular_sign")==1,
          "Angular zero radii or exact per-orbit periods were misclassified.");
    const auto evaluate=[](const json& graph,const char* x,const char* y,const char* expected) {
        ScalarContext value;
        const auto result=value.substitute(value.parse(stringAt(graph)),{{"x",value.parse(x)},{"y",value.parse(y)}});
        return value.isZero(value.sub(result,value.parse(expected)));
    };
    check(isolated.at("orbit_embedding_materialized")==1&&
          evaluate(isolated.at("entries").at(0),"1","0","1/10")&&
          evaluate(isolated.at("entries").at(0),"3","0","3/26"),
          "The rational lift graph did not solve both distinct angular rates.");

    ScalarContext family;
    const auto continuum=run(family,"classify_radial_orbits",
        {"-y*("+s+"-1)","x*("+s+"-1)","-("+s+"+1)*z+x"},{"x","y","z"});
    check(continuum.at("coverage_complete")==1&&continuum.at("orbit_count")==-1&&
          continuum.at("stationary_radius_roots").size()==1&&
          continuum.at("least_period_over_pi_formula").get<std::string>().starts_with("2/abs(")&&
          continuum.at("transverse_spectrum").at("method")=="radial_triangular_diag_sturm"&&
          evaluate(continuum.at("entries").at(0),"2","0","5/17"),
          "A punctured continuum or its independent radial lift rate was lost.");

    ScalarContext algebraic;
    const auto irrational=run(algebraic,"classify_radial_orbits",
        {"x*("+s+"^2-2)-y*("+s+"+1)","y*("+s+"^2-2)+x*("+s+"+1)","-z"},
        {"x","y","z"});
    const auto& irrationalBounds=irrational.at("period_over_pi_intervals").at("entries");
    const Exact left(stringAt(irrationalBounds.at(0))),right(stringAt(irrationalBounds.at(1)));
    check(left<right&&left>Exact(82)/100&&right<Exact(84)/100&&
          (Exact(2)/left-1)*(Exact(2)/left-1)>=2&&(Exact(2)/right-1)*(Exact(2)/right-1)<=2,
          "The exact rational period bracket did not enclose the algebraic value 2/(1+sqrt(2)).");

    ScalarContext closeRate;
    const auto slow=run(closeRate,"classify_radial_orbits",
        {"x*("+s+"^2-2)-y*("+s+"^2-2+1/1073741824)",
         "y*("+s+"^2-2)+x*("+s+"^2-2+1/1073741824)","-z"},
        {"x","y","z"});
    check(slow.at("orbit_count")==1&&slow.at("period_over_pi_intervals").at("entries")==
              json::array({"2147483648","2147483648"}),
          "Reduction at the isolated radius did not recover a small exact angular rate.");

    ScalarContext rescaled;
    const auto shared=run(rescaled,"classify_radial_orbits",
        {"-y","x","("+s+"+1)*(-z-3*w)","("+s+"+1)*(3*z-w)"},{"x","y","z","w"});
    check(shared.at("coverage_complete")==1&&shared.at("transverse_spectrum").at("method")=="nonvanishing_radial_rescaling",
          "A rescaled dense hyperbolic lift was not certified.");
    ScalarContext dense;
    const auto dominant=run(dense,"classify_radial_orbits",
        {"-y","x","-("+s+"+2)*z+w+x",s+"*z-(3+2*"+s+")*w"},
        {"x","y","z","w"});
    check(dominant.at("coverage_complete")==1&&dominant.at("orbit_embedding_materialized")==1&&
          dominant.at("transverse_spectrum").at("method")=="radial_row_dominance_sturm"&&
          evaluate(dominant.at("entries").at(0),"1","0","73/233"),
          "Independent polynomial couplings did not preserve their certified mode graph.");
    ScalarContext refused;
    const auto crossing=run(refused,"classify_radial_orbits",{"-y","x","("+s+"-1)*z"},{"x","y","z"});
    check(crossing.at("coverage_complete")==0&&crossing.at("orbit_count")==-2,
          "An unverified transverse eigenvalue crossing was labelled exhaustive.");

    const std::string q="(x+z)",chartRadius="("+q+"^2+y^2)",lift="-z+"+q;
    ScalarContext charted;
    const auto chart=run(charted,"classify_radial_orbits",
        {"-y*("+chartRadius+"-4)-("+lift+")",q+"*("+chartRadius+"-4)",lift},
        {"x","y","z"},{{"chart",{"x+z","y","z"}},{"inverse",{"x-z","y","z"}}});
    check(chart.at("chart_verified")==1&&chart.at("coverage_complete")==1&&
          evaluate(chart.at("orbit_embedding").at("entries").at(0),"1","0","9/10"),
          "A rational lift graph was not composed with its verified inverse chart.");
}

void affineHeteroclinicConnection() {
    const auto verify=[](const json& field,json options=json::object()) {
        ScalarContext context;
        return run(context,"certify_affine_connection",field,{"x","y"},options.empty()?
            json{{"start",{"0","1"}},{"finish",{"1","3"}},{"parameter","s"}}:options);
    };
    const auto front=verify({"-x^2*(1-x)^3","-2*x^2*(1-x)^3"});
    ScalarContext c;
    check(front.at("connection_type")=="heteroclinic"&&front.at("direction")==-1&&
          front.at("entries")==json::array({"1","0","3","1"})&&
          front.at("start_vanishing_order")==2&&front.at("finish_vanishing_order")==3&&
          front.at("interior_equilibria")==0&&
          equal(c,front.at("segment_speed"),"-s^2*(1-s)^3")&&
          equal(c,front.at("segment_path").at("entries").at(1),"1+2*s"),
          "Exact affine heteroclinic proof failed to orient a degenerate front.");
    const auto separator=verify({"x*(1-x)*(1-2*x)^2","2*x*(1-x)*(1-2*x)^2"});
    check(separator.at("outcome")=="interior_equilibrium"&&separator.at("interior_equilibria")==1,
          "An even-multiplicity internal equilibrium was missed.");
    check(verify({"x*(1-x)","x*(1-x)"}).at("outcome")=="tangency_failed"&&
          verify({"0","y-2*x-1"}).at("outcome")=="stationary_segment"&&
          verify({"1","2"}).at("outcome")=="endpoint_not_equilibrium",
          "The affine connection misclassified a non-invariant or stationary segment.");
    const auto noParameter=verify({"x*(1-x)","2*x*(1-x)"},
        {{"start",{"0","1"}},{"finish",{"1","3"}}});
    check(noParameter.at("direction")==1&&noParameter.at("parameter_id")=="penta_connection_segment_s",
          "The affine connection failed with an automatically selected segment parameter.");
    rejects([&]{(void)verify({"x*(1-x)","2*x*(1-x)"},
        {{"start",{"0","1"}},{"finish",{"1","3"}},{"parameter","x"}});},1);
    rejects([&]{(void)verify({"x*(1-x)*(y-1)^33","2*x*(1-x)*(y-1)^33"});},7);
}

void rationalConnectingOrbits() {
    const auto run=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"verify_rational_connection").value();
    };
    json request={{"action","verify_rational_connection"},{"entries",{"y","x-2*x^3"}},{"variables",{"x","y"}},
        {"path",{"2*s*(1-s)/(s^2+(1-s)^2)","2*s*(1-s)*((1-s)^2-s^2)/(s^2+(1-s)^2)^2"}},
        {"parameter","s"},{"rate","1"}};
    const auto homoclinic=run(request);
    check(homoclinic.at("connection_type")=="homoclinic"&&homoclinic.at("path_identity_verified")==1&&
          homoclinic.at("start_planar_saddle")==1&&homoclinic.at("end_planar_saddle")==1&&
          homoclinic.at("entries")==json::array({"0","0","0","0"}),
          "The exact homoclinic loop and both saddle endpoint limits were not verified.");
    request["rate"]="2";
    const auto wrongClock=run(request);
    check(wrongClock.at("outcome")=="flow_identity_failed",
          "The connecting-orbit check accepted the wrong physical time scale.");

    request["variables"]={"x"};
    request["entries"]={"x*(1-x)"};
    request["path"]={"s"};
    request["rate"]="1";
    const auto heteroclinic=run(request);
    check(heteroclinic.at("connection_type")=="heteroclinic"&&
          heteroclinic.at("entries")==json::array({"0","1"}),
          "The logistic connection did not reproduce its distinct equilibria.");
    request["path"]={"s/(s-1/2)^2"};
    check(run(request).at("outcome")=="path_has_pole","An interior even-order pole was missed by Sturm checks.");
    request["path"]={"s*(s-1/2)/(s-1/2)"};
    check(run(request).at("outcome")=="source_domain_excludes_path","A canceled source pole was ignored.");
    request["path"]={"0"};
    check(run(request).at("outcome")=="constant_path","A constant equilibrium was reported as a connection.");
}
void testGeodesicField() {
#ifdef PENTA_HAVE_FLINT
    ScalarContext c;
    const auto output=run(c,"geodesic_field",{"1","0","0","r^2"},{"r","theta"},
        {{"rows",2},{"columns",2},{"velocities",{"vr","vt"}}});
    check(output.at("metric_speed_verified")==1&&output.at("state_count")==4&&
          equal(c,output.at("entries").at(0),"vr")&&equal(c,output.at("entries").at(1),"vt")&&
          equal(c,output.at("entries").at(2),"r*vt^2")&&equal(c,output.at("entries").at(3),"-2*vr*vt/r")&&
          !output.at("conditions").empty(),
          "The polar geodesic field lost an acceleration, a domain guard or speed conservation.");
    ScalarContext singular;
    rejects([&] { (void)run(singular,"geodesic_field",{"0"},{"x"},
        {{"rows",1},{"columns",1},{"velocities",{"v"}}}); },2);
    ScalarContext repeated;
    rejects([&] { (void)run(repeated,"geodesic_field",{"1"},{"x"},
        {{"rows",1},{"columns",1},{"velocities",{"x"}}}); },1);
#endif
}

void testPrimeFieldIdeals() {
    ScalarContext c;
    const auto options = json{{"prime",5}};
    const auto basis = run(c,"modular_groebner",{"x*y-1","y^2+1"},{"x","y"},options);
    check(basis.at("verification") == "algebraic_certificate_verified" &&
          basis.at("coefficient_domain") == "prime_field" && basis.at("prime") == 5 &&
          basis.at("is_reduced_basis") == true && basis.at("rows") == 2,
          "The reduced GF(5) basis is missing verification.");
    check(equal(c,basis["entries"][0],"x+y") && equal(c,basis["entries"][1],"y^2+1") &&
          basis["membership_certificates"].size()==2,
          "The prime-field reduced basis or its original-generator certificate is wrong.");
    const auto normal = run(c,"modular_normal_form",{"x^2+1"},{"x","y"},
                            {{"prime",5},{"rhs",{"x*y-1","y^2+1"}}});
    check(normal["member"] == true && normal["entries"][0]=="0" && normal["quotients"].size()==2,
          "Prime-field normal form failed an ideal-member certificate.");
    const auto rational = run(c,"modular_normal_form",{"2/3*x+7"},{"x"},
                              {{"prime",5},{"rhs",{"x^2"}}});
    check(rational["member"]==false && equal(c,rational["entries"][0],"4*x+2"),
          "Reduction did not use the modular reciprocal of a rational coefficient.");
    const auto binary = run(c,"modular_normal_form",{"(x+y)^2"},{"x","y"},
                            {{"prime",2},{"rhs",json::array()}});
    check(equal(c,binary["entries"][0],"x^2+y^2"),"Characteristic two did not cancel the mixed term.");
    const auto unit = run(c,"modular_groebner",{"3","x^2+1"},{"x"},options);
    check(unit["rows"]==1 && unit["entries"][0]=="1","A prime-field unit ideal has reduced basis [1].");
    const auto zero = run(c,"modular_groebner",{"5*x"},{"x"},options);
    check(zero["rows"]==0 && zero["entries"].empty(),"A zero generator survived reduction.");
    const auto maxPrime = run(c,"modular_normal_form",{"(2147483646*x)^2"},{"x"},
                             {{"prime",2147483647},{"rhs",json::array()},{"order","grevlex"}});
    check(equal(c,maxPrime["entries"][0],"x^2"),"Largest supported prime and exact multiplication overflowed.");

    rejects([&] { (void)run(c,"modular_groebner",{"x"},{"x"},{{"prime",9}}); },1);
    rejects([&] { (void)run(c,"modular_groebner",{"x/5"},{"x"},options); },1);
    rejects([&] { (void)run(c,"modular_groebner",{"x^25"},{"x"},options); },7);
    ScalarContext approximate;
    rejects([&] { (void)run(approximate,"modular_groebner",{"approx(0.5)*x"},{"x"},options); },1);
    ScalarContext guarded;
    rejects([&] { (void)run(guarded,"modular_groebner",{"x/x"},{"x"},options); },1);
}

void testPrimeFieldPrimaryDecomposition() {
    ScalarContext context;
    const auto decompose=[&](json entries,json variables,json options) {
        options["entries"]=std::move(entries);
        options["variables"]=std::move(variables);
        const auto found=executePolynomials(context,options,"modular_primary_decompose");
        check(found.has_value(),"Prime-field primary operation is missing.");
        check(found->at("representation")=="prime_field_primary_decomposition",
              "Prime-field primary result lost its representation.");
        return *found;
    };
    const auto thin=decompose({"x^2-x","y^2-y","x*y"},{"x","y"},{{"prime",2}});
    check(thin.at("complete")==1&&thin.at("component_count")==3&&thin.at("quotient_dimension")==3&&
          thin.at("radical_dimension")==3&&thin.at("residue_degrees")==json({1,1,1}),
          "Three GF(2) points require more than one Frobenius-fixed separating coordinate.");
    const auto layered=decompose({"(x^2+x+1)^2","y^2-y"},{"x","y"},{{"prime",2}});
    check(layered.at("complete")==1&&layered.at("component_count")==2&&layered.at("quotient_dimension")==8&&
          layered.at("radical_dimension")==4&&layered.at("component_lengths")==json({2,2})&&
          layered.at("residue_degrees")==json({2,2})&&layered.at("nilradical_generators").size()==4,
          "Prime-field primary decomposition lost a shared residue field or its nilpotent thickening.");
    const auto local=decompose({"x^2","y^2"},{"x","y"},{{"prime",2}});
    check(local.at("complete")==1&&local.at("component_count")==1&&local.at("quotient_dimension")==4&&
          local.at("radical_dimension")==1&&local.at("component_lengths")==json({4}),
          "A noncyclic local quotient lost its two nilpotent directions.");
    const auto maximum=decompose({"x^24"},{"x"},{{"prime",2}});
    check(maximum.at("complete")==1&&maximum.at("component_lengths")==json({24})&&
          maximum.at("radical_dimension")==1&&maximum.at("frobenius_iterations")==5,
          "The maximal quotient did not preserve the full Frobenius nilpotence chain.");
    const auto largePrime=decompose({"x^2-1"},{"x"},{{"prime",257},{"order","grevlex"}});
    check(largePrime.at("complete")==1&&largePrime.at("component_count")==2&&largePrime.at("radical_dimension")==2,
          "The boundary prime or graded reverse lexicographic order lost an exact factor.");
    const auto unit=decompose({"1"},{"x"},{{"prime",2}});
    check(unit.at("complete")==1&&unit.at("outcome")=="unit_ideal"&&unit.at("entries").empty(),
          "The unit ideal must have an empty primary decomposition.");
    const auto positive=decompose({"x*y+1"},{"x","y"},{{"prime",2}});
    const auto tooLarge=decompose({"x^5","y^5"},{"x","y"},{{"prime",2}});
    check(positive.at("complete")==1&&positive.at("krull_dimension")==1&&positive.at("component_count")==1&&
          tooLarge.at("complete")==0&&tooLarge.at("outcome")=="finite_quotient_limit",
          "A hyperbola needs one certified positive-dimensional prime and the large finite quotient remains bounded.");
    rejects([&]{(void)decompose({"x"},{"x"},{{"prime",263}});},1);
}

void testPositiveDimensionalPrimeFieldDecomposition() {
    const auto decompose=[](json entries,json variables,const char* order="lex") {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(variables)},
            {"prime",2},{"order",order}},"modular_primary_decompose").value();
    };
    const auto hasEmbeddedDimensions=[](const json& result) {
        auto dimensions=result.at("component_krull_dimensions").get<std::vector<std::size_t>>();
        std::ranges::sort(dimensions);
        return dimensions==std::vector<std::size_t>{1,2,2};
    };
    const auto monomial=decompose({"((x+y)^2+y^2)*y","x*y^2"},{"x","y","z"});
    check(monomial.at("complete")==1&&monomial.at("decomposition_method")=="monomial_intersection"&&
          monomial.at("component_count")==3&&monomial.at("krull_dimension")==2&&
          hasEmbeddedDimensions(monomial),
          "Characteristic-two monomial reduction must retain two coordinate primes and an embedded prime.");
    const auto zero=decompose({"0"},{"x","y"});
    check(zero.at("complete")==1&&zero.at("outcome")=="zero_ideal"&&zero.at("krull_dimension")==2&&
          zero.at("entries")==json::array({"1","0"}),"The prime-field polynomial ring must be a prime component.");
    const auto extension=decompose({"(u^2+u+1)^2","y^2-y"},{"u","t","y"},"grevlex");
    check(extension.at("complete")==1&&extension.at("decomposition_method")=="finite_fibre_polynomial_extension"&&
          extension.at("component_count")==2&&extension.at("krull_dimension")==1&&
          extension.at("fibre_dimension")==8&&extension.at("fibre_radical_dimension")==4&&
          extension.at("finite_primary_evidence").at("residue_degrees")==json::array({2,2}),
          "Polynomial extension lost the finite Frobenius factors or their quadratic residue fields.");
    const auto product=decompose({"(u^2+u+1)^2","x^2*y","x*y^2"},{"x","u","y","z"});
    check(product.at("complete")==1&&product.at("decomposition_method")=="finite_fibre_monomial_product"&&
          product.at("component_count")==3&&product.at("krull_dimension")==2&&
          product.at("quotient_dimension")==-1&&product.at("fibre_dimension")==4&&
          product.at("fibre_radical_dimension")==2&&
          product.at("finite_coordinates")==json::array({"u"})&&
          product.at("remaining_coordinates")==json::array({"x","y","z"})&&
          hasEmbeddedDimensions(product),
          "The disjoint finite and monomial blocks lost a primary factor or free coordinate.");
    const auto& radicals=product.at("radical_components").at("entries");
    for(const auto& branch:{"1","2","3"}) {
        bool seen=false;
        for(std::size_t row=0;row<radicals.size();row+=2)if(radicals.at(row)==branch) {
            ScalarContext verifier;
            seen=seen||equal(verifier,radicals.at(row+1),"u^2+u+1");
        }
        check(seen,"The quadratic residue prime must be lifted to every coordinate component.");
    }
    const auto coupled=decompose({"x*y+1","u*x"},{"x","y","u","z"});
    check(coupled.at("complete")==1&&coupled.at("krull_dimension")==2&&coupled.at("component_count")==1&&
          coupled.at("coupled_evidence").at("method")=="localized_linear_graph",
          "A localized hyperbola and an interacting generator did not recover their prime ideal.");
    const auto largePrime=[](json entries,json variables,std::int64_t modulus) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(variables)},
            {"prime",modulus}},"modular_primary_decompose").value();
    };
    const auto largeGraph=largePrime({"x*y-1","u*x"},{"x","y","u","z"},2147483647);
    check(largeGraph.at("complete")==1&&largeGraph.at("component_count")==1&&largeGraph.at("krull_dimension")==2,
          "A large-prime polynomial graph incorrectly required a finite Frobenius certificate.");
    const auto unsupported=largePrime({"x^2+y^2+1","z^2+y^2+2"},{"x","y","z"},65537);
    check(unsupported.at("complete")==0&&unsupported.at("execution")=="partial"&&
          unsupported.at("outcome")=="positive_dimensional_quotient",
          "An unresolved large-prime positive-dimensional ideal was certified.");
    const auto twisted=decompose({"x*z-y^2","x*w-y*z","y*w-z^2"},{"x","y","z","w"},"grevlex");
    check(twisted.at("complete")==1&&twisted.at("component_count")==1&&twisted.at("krull_dimension")==2&&
          twisted.at("evidence")=="exact_prime_field_primary_intersection",
          "The interacting twisted cubic cone lost its prime-field graph certificate.");
#ifdef PENTA_HAVE_FLINT
    const auto thick=decompose({"x*(x*y-z^2)^2","y*(x*y-z^2)^2"},{"x","y","z"});
    check(thick.at("complete")==1&&thick.at("component_count")==2&&
          thick.at("krull_dimension")==2,
          "A nonmonomial saturation split lost the doubled cone's scheme multiplicity.");
    auto modularCheck=[](const json& answer) {
        ScalarContext verifier;
        const auto& output=answer.at("entries");
        json cone=json::array();
        const auto& dimensions=answer.at("component_krull_dimensions");
        const auto highest=std::ranges::find(dimensions,json(2));
        const auto index=std::to_string(highest-dimensions.begin()+1);
        for(std::size_t i=0;i<output.size();i+=2)
            if(output.at(i)==index)cone.push_back(output.at(i+1));
        const auto nonradical=executePolynomials(verifier,{{"entries",{"x*y-z^2"}},{"variables",{"x","y","z"}},
            {"prime",2},{"rhs",cone}},"modular_normal_form").value();
        check(!nonradical.at("member").get<bool>(),"The closed leaf was replaced by its radical.");
    };
    modularCheck(thick);
    const auto widePower=largePrime({"x*(x*y-z^2)^2","y*(x*y-z^2)^2"},{"x","y","z"},65537);
    check(widePower.at("complete")==1&&widePower.at("component_count")==2&&widePower.at("krull_dimension")==2,
          "A large prime incorrectly blocked an independently certified irreducible factor power.");
#endif
}

void testPrimeFieldProjections() {
    ScalarContext c;
    const auto elimination=run(c,"modular_eliminate",{"x-y^2","x*z-1"},{"x","y","z"},
        {{"prime",5},{"eliminate",1}});
    check(elimination["eliminated_count"]==1&&elimination["retained_variables"]==json({"y","z"})&&
          elimination["rows"]==1&&equal(c,elimination["entries"][0],"y^2*z+4"),
          "The certified GF(5) elimination basis retained an eliminated coordinate or missed a relation.");
    const auto verify=[&](const json& answer,std::string lhs,const char* first,const char* second,const json& variables) {
        const auto& certificate=answer["membership_certificates"][0];
        const auto difference=lhs+"-("+certificate[0].get<std::string>()+")*("+first+")-("+
            certificate[1].get<std::string>()+")*("+second+")";
        check(run(c,"modular_normal_form",{difference},variables,{{"prime",5},{"rhs",json::array()}})["member"]==true,
              "An exported prime-field projection certificate did not reconstruct its equation.");
    };
    verify(elimination,elimination["entries"][0].get<std::string>(),"x-y^2","x*z-1",{"x","y","z"});

    const auto saturated=run(c,"modular_saturate",{"x^2*y","x*y^2"},{"x","y"},
        {{"prime",5},{"factor","x"}});
    check(saturated["rows"]==1&&equal(c,saturated["entries"][0],"y")&&
          saturated["saturation_exponents"].size()==1&&equal(c,saturated["saturation_factor"],"x"),
          "Auxiliary inverse elimination did not saturate the nonreduced product ideal.");
    verify(saturated,"(x^"+saturated["saturation_exponents"][0].get<std::string>()+")*y",
           "x^2*y","x*y^2",{"x","y"});
    const auto zero=run(c,"modular_saturate",{"x^2*y"},{"x","y"},
        {{"prime",5},{"factor","5*x"}});
    check(zero["rows"]==1&&zero["entries"]==json({"1"})&&zero["saturation_exponents"][0]!="0",
          "Saturation by the zero residue must give the unit ideal with a positive certificate power.");
    const auto constant=run(c,"modular_saturate",{"x^2*y"},{"x","y"},
        {{"prime",5},{"factor","1/2"}});
    check(constant["rows"]==1&&equal(c,constant["entries"][0],"x^2*y"),
          "Saturation by a field unit changed the ideal.");
    const auto all=run(c,"modular_eliminate",{"x-y"},{"x","y"},{{"prime",5},{"eliminate",2}});
    check(all["retained_variables"].empty()&&all["entries"].empty(),
          "Eliminating every coordinate from a proper ideal must leave the zero ideal in the coefficient field.");
    rejects([&]{run(c,"modular_eliminate",{"x"},{"x"},{{"prime",5},{"eliminate",0}});},1);
    rejects([&]{run(c,"modular_eliminate",{"x"},{"x"},{{"prime",5},{"eliminate",1},{"order","grlex"}});},1);
    rejects([&]{run(c,"modular_saturate",{"x"},{"x"},{{"prime",5},{"factor","x/5"}});},1);
}

void testRationalDifferentialOperators() {
    const auto factor=[](json coefficients,json options) {
        ScalarContext context;
        return run(context,"operator_factor",std::move(coefficients),{"x"},std::move(options));
    };
    ScalarContext checkContext;
    const auto discovered=factor({"-2","0","x^2+1"},{{"search","rational_solution"},{"degree",2}});
    check(discovered.at("outcome")=="exact_factor"&&discovered.at("right_order")==1&&
          equal(checkContext,discovered.at("solution_witness"),"x^2+1")&&
          equal(checkContext,discovered.at("right_factor").at("entries").at(0),"-2*x/(x^2+1)")&&
          equal(checkContext,discovered.at("entries").at(1),"x^2+1"),
          "An automatically discovered nonconstant logarithmic derivative did not divide exactly.");
    const auto fixed=factor({"-2","0","x^2"},{{"search","rational_solution"},{"degree",0},{"denominator","x"}});
    check(fixed.at("outcome")=="exact_factor"&&equal(checkContext,fixed.at("solution_witness"),"1/x")&&
          equal(checkContext,fixed.at("right_factor").at("entries").at(0),"1/x"),
          "The fixed nonconstant denominator did not produce a genuine rational solution factor.");
    const auto supplied=factor({"-2","0","x^2+1"},{{"coefficient_field","rational"},{"right",{"-2*x","x^2+1"}}});
    check(supplied.at("outcome")=="exact_factor"&&equal(checkContext,supplied.at("entries").at(0),"0")&&
          equal(checkContext,supplied.at("entries").at(1),"1"),
          "Right division with a variable leading coefficient did not return the ordered quotient D.");
    const auto bad=factor({"-2","0","x^2+1"},{{"coefficient_field","rational"},{"right",{"0","x^2+1"}}});
    check(bad.at("outcome")=="nonzero_remainder"&&equal(checkContext,bad.at("remainder").at("entries").at(0),"-2"),
          "A rational right divisor with nonzero remainder was accepted.");
    const auto exhausted=factor({"1","0","1"},{{"search","rational_solution"},{"degree",4}});
    check(exhausted.at("outcome")=="no_factor_in_declared_family","A missing rational solution produced a factor.");
    const auto common=[](json left,json right) {
        ScalarContext context;
        return run(context,"operator_closure",std::move(left),{"x"},
            {{"right",std::move(right)},{"closure","greatest_common_right_divisor"}});
    };
    const auto gcd=common({"-2","0","x^2+1"},{"-2*x-2","x^2+1","x^2+1"});
    check(gcd.at("result_order")==1&&equal(checkContext,gcd.at("entries").at(0),"-2*x/(x^2+1)")&&
          equal(checkContext,gcd.at("entries").at(1),"1")&&gcd.contains("left_bezout")&&
          gcd.contains("right_bezout")&&gcd.at("verification_method")=="ordered_divisions_and_left_bezout_identity",
          "The monic common factor or its ordered Bezout certificate did not verify.");
    const auto relativelyPrime=common({"1","1"},{"-1","1"});
    check(relativelyPrime.at("result_order")==0&&equal(checkContext,relativelyPrime.at("entries").at(0),"1"),
          "The Euclidean gcd of two relatively prime operators must be one.");
    const auto rationals=common({"-1/x","1"},{"-1/x","1"});
    check(rationals.at("result_order")==1&&!rationals.at("conditions").empty()&&
          std::ranges::any_of(rationals.at("conditions"),[&](const auto& condition) {
              return condition.at("relation")=="nonzero"&&equal(checkContext,condition.at("expression"),"x");
          }),"The exact rational operator field lost its source pole.");
}

void testFuchsianRankOneFactorization() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](json coefficients,json options=json::object()) {
        ScalarContext context;
        options["search"]="fuchsian_rank_one";
        return run(context,"operator_factor",std::move(coefficients),{"x"},std::move(options));
    };
    ScalarContext context;
    const json legendre={"42","-2*x","1-x^2"};
    const auto factor=solve(legendre);
    check(factor.at("outcome")=="exact_factor"&&factor.at("rank_one_search_complete")==1&&
          factor.at("right_order")==1&&factor.at("rank_one_families_tested")==1&&
          equal(context,factor.at("polynomial_witness"),"x^6-15*x^4/11+5*x^2/11-5/231")&&
          equal(context,factor.at("remainder").at("entries").at(0),"0")&&
          !factor.at("conditions").empty(),
          "The Fuchsian search did not discover and certify the Legendre polynomial factor.");
    const auto capped=solve(legendre,{{"max_degree",2}});
    check(capped.at("outcome")=="rank_one_search_unresolved"&&capped.at("rank_one_search_complete")==0,
          "A polynomial cap incorrectly certified absence of a first-order factor.");
    const json hypergeometric={"-1/2","3*x/2-1/2","x*(x-1)"};
    const auto firstTuple=solve(hypergeometric,{{"max_families",1}});
    const auto bothTuples=solve(hypergeometric,{{"max_families",2}});
    check(firstTuple.at("outcome")=="rank_one_search_unresolved"&&firstTuple.at("rank_one_residue_tuples")==1&&
          bothTuples.at("outcome")=="exact_factor"&&bothTuples.at("rank_one_residue_tuples")==2,
          "A capped residue enumeration lost the second candidate or falsely certified a negative result.");
    const auto fractional=solve({"1/3","-x/6","x^2"});
    check(fractional.at("outcome")=="exact_factor"&&
          equal(context,fractional.at("logarithmic_derivative"),"1/(2*x)"),
          "An exact fractional exponent was omitted from the residue search.");
    const auto absent=solve({"1-3*x","3*x^2-1","x^3-x"});
    check(absent.at("outcome")=="no_rational_rank_one_factor"&&absent.at("rank_one_search_complete")==1&&
          absent.at("rank_one_families_tested")==1,
          "Exhaustion of the Heun polynomial kernel did not certify absence.");
    const auto noResidues=solve({"-2","x","x^2"});
    check(noResidues.at("outcome")=="no_rational_rank_one_factor"&&noResidues.at("rank_one_search_complete")==1&&
          noResidues.at("rank_one_families_tested")==0,
          "Irrational indicial exponents incorrectly admitted a rational logarithmic derivative.");
    const auto gauge=solve({"x^2-1-2/x^2","-2*x","1"});
    check(gauge.at("outcome")=="exact_factor"&&gauge.at("gauge_mode")=="automatic_trace_gauge"&&
          equal(context,gauge.at("fuchsian_gauge"),"x")&&
          equal(context,gauge.at("logarithmic_derivative"),"(x^2-1)/x"),
          "Automatic exponential gauge recovery did not certify the original irregular factor.");
    const auto supplied=solve({"x^2-1-2/x^2","-2*x","1"},{{"logarithmic_rate","x"}});
    check(supplied.at("outcome")=="exact_factor"&&supplied.at("gauge_mode")=="supplied_rational_exponential",
          "The supplied common gauge did not recover the regular-singular equation.");
    const auto irregular=solve({"-x","0","1"});
    check(irregular.at("outcome")=="fuchsian_class_unsupported"&&irregular.at("rank_one_search_complete")==0,
          "An unsupported irregular singularity incorrectly certified a negative result.");
    const auto nonsplit=solve({"-2","2*x","x^2+1"});
    check(nonsplit.at("outcome")=="fuchsian_class_unsupported"&&nonsplit.at("rank_one_search_complete")==0,
          "A nonsplit finite singularity incorrectly certified a negative result.");
#endif
}

void testAlgebraicPoleExteriorFactorization() {
#ifdef PENTA_HAVE_FLINT
    // Theta=(x^2+1)D-1, L=(Theta^2-2)(Theta^2-3).
    const std::string f="(x^2+1)";
    const json input={"2",
        f+"*(8*x^3+16*x*"+f+"-16*x^2-8*"+f+"+2*x+6)",
        f+"^2*(28*x^2+8*"+f+"-24*x+1)",
        f+"^3*(12*x-4)",f+"^4"};
    const auto solve=[&](json options) {
        ScalarContext context;
        options["search"]="fuchsian_algebraic_exterior";
        return run(context,"operator_factor",input,{"x"},std::move(options));
    };
    ScalarContext context;
    const auto answer=solve(json::object());
    check(answer.at("outcome")=="exact_factor"&&answer.at("right_order")==2&&answer.at("exterior_search_complete")==1&&
          answer.at("exterior_attempts").front().at("outcome")=="no_factor"&&
          equal(context,answer.at("remainder").at("entries").at(0),"0")&&
          equal(context,answer.at("right_factor").at("entries").at(1),"(2*x-2)/(x^2+1)"),
          "The nonsplit search did not recover a genuine higher-order factor after excluding rank one.");
    const auto& pole=answer.at("exterior_attempts").back().at("indicial").at("finite_compound_exponents").front();
    check(equal(context,pole.at("pole_divisor"),"x^2+1")&&
          pole.at("residue_polynomials").size()==1&&
          equal(context,pole.at("residue_polynomials").front().at("compound_exponent"),"-x")&&
          pole.at("residue_polynomials").front().at("gauge_trace")=="-10",
          "The nonsplit jet gauge did not preserve its nonconstant compound exponent and trace.");
    const auto bounded=solve({{"factor_order",2},{"max_degree",2}});
    check(bounded.at("outcome")=="exterior_search_unresolved"&&bounded.at("exterior_search_complete")==0,
          "An exterior polynomial degree cap was incorrectly treated as an impossibility certificate.");
#endif
}

void testAlgebraicPoleRankOneFactorization() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](json coefficients,json options=json::object()) {
        ScalarContext context;
        options["search"]="fuchsian_algebraic_rank_one";
        return run(context,"operator_factor",std::move(coefficients),{"x"},std::move(options));
    };
    ScalarContext context;
    const auto complexPole=solve({"2*x-1","0","(x^2+1)^2"});
    check(complexPole.at("outcome")=="exact_factor"&&complexPole.at("rank_one_search_complete")==1&&
          complexPole.at("right_order")==1&&equal(context,complexPole.at("logarithmic_derivative"),"1/(x^2+1)")&&
          equal(context,complexPole.at("remainder").at("entries").at(0),"0"),
          "The exact residue-field trace equations did not recover the factor over conjugate complex poles.");
    const auto& complexCertificate=complexPole.at("fuchsian_data").at("irreducible_finite_pole_divisors").front();
    check(complexCertificate.at("residue_polynomials").size()==2&&
          std::ranges::any_of(complexCertificate.at("residue_polynomials"),[&](const auto& residue) {
              return equal(context,residue.at("residue"),"-x/2")&&residue.at("trace")=="0";
          }),"The recovered complex-pole residue is missing its nonconstant field representation.");
    const auto cubicPole=solve({"3*x^2-1","0","(x^3-2)^2"});
    check(cubicPole.at("outcome")=="exact_factor"&&cubicPole.at("rank_one_search_complete")==1&&
          equal(context,cubicPole.at("logarithmic_derivative"),"1/(x^3-2)"),
          "A cubic pole field did not supply its Galois-equivariant rational derivative.");
    const auto wrongField=solve({"1","0","(x^2+1)^2"});
    check(wrongField.at("outcome")=="no_rational_rank_one_factor"&&wrongField.at("rank_one_search_complete")==1&&
          wrongField.at("fuchsian_data").at("irreducible_finite_pole_divisors").front().at("residue_polynomials").empty(),
          "Equal degree alone falsely embedded a real quadratic exponent into the imaginary pole field.");
    const auto capped=solve({"42","-2*x","1-x^2"},{{"max_degree",2}});
    check(capped.at("outcome")=="rank_one_search_unresolved"&&capped.at("rank_one_search_complete")==0,
          "The algebraic-pole mode falsely certified absence after the global degree cap.");
    const auto split=solve({"42","-2*x","1-x^2"});
    check(split.at("outcome")=="exact_factor"&&
          equal(context,split.at("polynomial_witness"),"x^6-15*x^4/11+5*x^2/11-5/231"),
          "The generalized mode changed the exact answer for a rational split pole.");
#endif
}

void testAutomaticFuchsianExteriorFactorization() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](json coefficients,json options) {
        ScalarContext context;
        options["search"]="fuchsian_exterior";
        return run(context,"operator_factor",std::move(coefficients),{"x"},std::move(options));
    };
    ScalarContext context;
    // The scalar indicial roots are irrational, but each conjugate pair sums to zero.
    const json euler={"6","-4*x","2*x^2","6*x^3","x^4"};
    const auto factors=solve(euler,{{"factor_order",2}});
    check(factors.at("outcome")=="exact_factor"&&factors.at("right_order")==2&&
          factors.at("exterior_search_complete")==1&&
          factors.at("exterior_attempts").back().at("degree_bound")==4&&
          factors.at("exterior_attempts").back().at("indicial").at("infinity_compound_exponents")==json({"0"})&&
          equal(context,factors.at("right_factor").at("entries").at(1),"1/x")&&
          (equal(context,factors.at("right_factor").at("entries").at(0),"-2/x^2")||
           equal(context,factors.at("right_factor").at("entries").at(0),"-3/x^2"))&&
          equal(context,factors.at("remainder").at("entries").at(0),"0"),
          "The inferred Fuchsian exterior gauges did not recover either conjugate pair.");
    const auto automatic=solve(euler,json::object());
    check(automatic.at("exterior_attempts").front().at("outcome")=="no_factor"&&automatic.at("right_order")==2,
          "Automatic order selection did not skip the certified missing scalar factor.");
    const auto capped=solve(euler,{{"factor_order",2},{"max_degree",3}});
    check(capped.at("outcome")=="exterior_search_unresolved"&&capped.at("exterior_search_complete")==0,
          "A degree bound discarded an admissible family while certifying a negative result.");
    const auto irreducible=solve({"-1","0","7*x^2","6*x^3","x^4"},{{"factor_order",2}});
    check(irreducible.at("outcome")=="no_rational_right_factor"&&irreducible.at("exterior_search_complete")==1,
          "An irreducible Euler operator did not exclude every admissible exterior family.");
    const auto gauged=solve({"x^2-1-2/x^2","-2*x","1"},{{"factor_order",1}});
    check(gauged.at("outcome")=="exact_factor"&&gauged.at("gauge_mode")=="automatic_trace_gauge"&&
          equal(context,gauged.at("exterior_logarithmic_gauge"),"(x^2-2)/x")&&
          (equal(context,gauged.at("wronskian_witness"),"x")||
           equal(context,gauged.at("wronskian_witness"),"-x")),
          "The exterior search did not transfer the exact logarithmic witness from the trace gauge.");
    const auto highOrderGauge=solve({"x^8-12*x^6+23*x^4+2*x^2+6","-4*x^7+30*x^5-22*x^3-4*x",
           "6*x^6-24*x^4+2*x^2","6*x^3-4*x^5","x^4"},{{"factor_order",2},{"logarithmic_rate","x"}});
    check(highOrderGauge.at("outcome")=="exact_factor"&&highOrderGauge.at("gauge_mode")=="supplied_rational_exponential"&&
          equal(context,highOrderGauge.at("right_factor").at("entries").at(1),"(1-2*x^2)/x")&&
          equal(context,highOrderGauge.at("exterior_logarithmic_gauge"),"(2*x^2-5)/x"),
          "The higher-order exterior jet transport did not preserve the original differential equation.");
#endif
}

void testExteriorPowerOperatorFactorization() {
    const auto solve=[](json coefficients,json options) {
        ScalarContext context;
        options["search"]="exterior_power";
        return run(context,"operator_factor",std::move(coefficients),{"x"},std::move(options));
    };
    ScalarContext context;
    const auto airy=solve({"-x^2-x","-2","1","0","1"},{{"factor_order",2},{"degree",3}});
    check(airy.at("outcome")=="exact_factor"&&airy.at("right_order")==2&&airy.at("result_order")==2&&
          airy.at("exterior_dimension")==6&&airy.at("verification_method")==
            "exterior_equations_Plucker_minors_and_ordered_recomposition"&&
          equal(context,airy.at("right_factor").at("entries").at(0),"-x")&&
          equal(context,airy.at("right_factor").at("entries").at(1),"0"),
          "The exterior equations did not find the irreducible Airy right factor.");
    const auto scanned=solve({"-x^2-x","-2","1","0","1"},{{"degree",3}});
    check(scanned.at("outcome")=="exact_factor"&&scanned.at("right_order")==2&&
          scanned.at("exterior_attempts").front().at("outcome")=="zero_kernel",
          "Automatic exterior order selection did not progress past the empty scalar solution space.");
    const auto twisted=solve({"x^2+x-2","x^2-3*x-3","1-2*x","1"},
        {{"factor_order",2},{"degree",3},{"logarithmic_rate","2*x"}});
    check(twisted.at("outcome")=="exact_factor"&&
          equal(context,twisted.at("right_factor").at("entries").at(0),"x^2-x-1")&&
          equal(context,twisted.at("right_factor").at("entries").at(1),"-2*x"),
          "The hyperexponential exterior gauge was not recovered.");
    const auto rational=solve({"2/(x-1)-1/(x-1)^2","1/(x-1)","2","1"},
        {{"factor_order",2},{"degree",2},{"denominator","x-1"}});
    check(rational.at("outcome")=="exact_factor"&&!rational.at("conditions").empty()&&
          equal(context,rational.at("right_factor").at("entries").at(0),"1/(x-1)"),
          "The fixed exterior denominator lost the right factor or its nonzero domain.");
    const auto projective=solve({"6","0","-5","0","1"},{{"factor_order",2},{"degree",0}});
    check(projective.at("outcome")=="exact_factor"&&projective.at("exterior_kernel_dimension")==2&&
          (equal(context,projective.at("right_factor").at("entries").at(0),"-2")||
           equal(context,projective.at("right_factor").at("entries").at(0),"-3")),
          "The two-dimensional exterior kernel did not yield a decomposable plane.");
    const auto absent=solve({"-1","3","-3","1"},{{"factor_order",2},{"degree",3}});
    check(absent.at("outcome")=="no_factor_in_declared_family"&&
          absent.at("exterior_attempts").front().at("outcome")=="zero_kernel",
          "A zero exterior kernel incorrectly produced a right factor.");
}

void testDifferentialOperators() {
    ScalarContext c;
    const auto compose=[&](const json& left,const json& right) {
        return run(c,"operator_compose",left,{"x"},{{"right",right}});
    };
    const auto dx=compose({"0","1"},{"x"});
    const auto xd=compose({"x"},{"0","1"});
    check(dx.at("verification")=="algebraic_certificate_verified"&&
          dx.at("coefficient_order")=="ascending_derivative_order"&&
          dx.at("result_order")==1&&dx.at("left_order")==1&&dx.at("right_order")==0&&
          equal(c,dx.at("entries")[0],"1")&&equal(c,dx.at("entries")[1],"x")&&
          equal(c,xd.at("entries")[0],"0")&&equal(c,xd.at("entries")[1],"x"),
          "D x - x D must equal the identity operator.");
    const auto second=compose({"0","0","1"},{"x^2"});
    check(second.at("result_order")==2&&equal(c,second.at("entries")[0],"2")&&
          equal(c,second.at("entries")[1],"4*x")&&equal(c,second.at("entries")[2],"x^2"),
          "Second-order composition lost the binomial cross term.");
    const auto applied=run(c,"operator_apply",second.at("entries"),{"x"},{{"argument","x^3/2"}});
    check(applied.at("left_order")==2&&applied.at("verification")=="algebraic_certificate_verified"&&
          equal(c,applied.at("entries")[0],"10*x^3"),
          "Differential application lost its exact rational action.");
    const auto zero=compose({"0","0"},{"1","0"});
    check(zero.at("result_order")==-1&&zero.at("left_order")==-1&&zero.at("right_order")==0&&
          zero.at("entries").size()==1&&equal(c,zero.at("entries")[0],"0"),
          "A zero operator or trailing zero coefficient was not normalized.");

    rejects([&]{(void)run(c,"operator_compose",{"x"},{"x","y"},{{"right",{"y"}}});},1);
    rejects([&]{(void)compose({},{"x"});},1);
    auto high=json::array();
    for(std::size_t i=0;i<16;++i)high.push_back("0");
    high.push_back("1");
    rejects([&]{(void)compose(high,{"0","1"});},7);
    ScalarContext approximate;
    rejects([&]{(void)run(approximate,"operator_apply",{"1"},{"x"},{{"argument","approx(0.5)*x"}});},1);
    ScalarContext guarded;
    rejects([&]{(void)run(guarded,"operator_compose",{"1"},{"x"},{{"right",{"x/x"}}});},1);
}

void testPolynomials() {
    ScalarContext c;
    const auto info = run(c, "polynomial_info", {"(x+y)^3", "0"}, {"x", "y"});
    check(info["polynomials"][0]["total_degree"] == 3, "missing degree");
    check(info["polynomials"][0]["leading_term"]["exponents"] == json({3, 0}), "wrong lex term");
    check(info["polynomials"][0]["terms"].size() == 4, "wrong binomial expansion");
    check(info["polynomials"][0]["terms"][1]["coefficient"] == "3", "wrong exact coefficient");
    check(info["polynomials"][1]["total_degree"].is_null(), "zero polynomial has nonzero degree");
    const auto div = run(c, "polynomial_divide", {"x^3+1"}, {"x"}, {{"rhs", {"x-1"}}});
    check(equal(c, div["entries"][0], "2") && equal(c, div["quotients"][0], "x^2+x+1"),
          "wrong exact polynomial division");
    const auto gcd = run(c, "polynomial_gcd", {"x^3-x", "x^2-1"});
    check(equal(c, gcd["entries"][0], "x^2-1"), "wrong univariate gcd");
    const auto lcm = run(c, "polynomial_lcm", {"x^2-x", "x^2-1"});
    check(equal(c, lcm["entries"][0], "x^3-x"), "wrong univariate lcm");
    const auto factor = run(c, "polynomial_squarefree", {"3*(x-1)^3*(x+2)^2"});
    check(factor["unit"] == "3" && factor["multiplicities"] == json({2, 3}),
          "square-free multiplicities were lost");
    check(equal(c, factor["entries"][0], "x+2") && equal(c, factor["entries"][1], "x-1"),
          "wrong square-free factors");
    check(equal(c, run(c, "polynomial_resultant", {"x^2-2", "x-3"})["entries"][0], "7"), "wrong quadratic resultant");
    check(equal(c, run(c, "polynomial_resultant", {"x-2", "x-3"})["entries"][0], "-1"), "wrong resultant sign");
    check(equal(c, run(c, "polynomial_discriminant", {"x^2-2"})["entries"][0], "8"), "wrong discriminant");
    rejects([&] { (void)run(c, "polynomial_info", {"x*sqrt(2)"}); }, 1);
    rejects([&] { (void)run(c, "polynomial_info", {"a*x"}); }, 1);
    rejects([&] { (void)run(c, "polynomial_info", {"x"}, {"x"}, {{"coefficient_domain", "Q(sqrt(2))"}}); }, 1);
    rejects([&] { (void)run(c, "polynomial_divide", {"x"}, {"x"}, {{"rhs", {"0"}}}); }, 2);
}

void testRational() {
    ScalarContext c;
    const auto result = run(c, "rational_normalize", {"(x^2-1)/(x-1)"});
    check(equal(c, result["entries"][0], "x+1"), "cancelled rational function is incorrect");
    check(equal(c, result["denominator"], "1"), "normalized denominator is not one");
    c.checkConditions({{"x", 2}});
    rejects([&] { c.checkConditions({{"x", 1}}); }, 2);
}

void testRationalField() {
    ScalarContext c;
    const json dimensions={{"rows",2},{"columns",2}};
    const auto field=run(c,"rational_field",{"(x^2-1)/(x-1)","1/(2*x)","1/x+1/x","(x+1)/(x+1)-1"},
                         {"x"},dimensions);
    check(field["rows"]==2&&field["columns"]==2,"rational matrix did not preserve its shape");
    check(equal(c,field["entries"][0],"x+1")&&equal(c,field["fractions"][1]["denominator"],"x")&&
          equal(c,field["fractions"][1]["numerator"],"1/2")&&
          equal(c,field["fractions"][2]["numerator"],"2")&&equal(c,field["entries"][3],"0"),
          "rational function arithmetic or canonical denominator failed");
    c.checkConditions({{"x",2}});
    rejects([&] { c.checkConditions({{"x",1}}); },2);
    rejects([&] { c.checkConditions({{"x",-1}}); },2);
    const json scalar={{"rows",1},{"columns",1}};
    rejects([&] { (void)run(c,"rational_field",{"x/(x-x)"},{"x"},scalar); },2);
    rejects([&] { (void)run(c,"rational_field",{"x+y"},{"x"},scalar); },1);
    ScalarContext cancelledDenominator;
    const std::string zero="((x+1)*(x-1)-(x^2-1))";
    rejects([&] { (void)run(cancelledDenominator,"rational_field",{zero+"/"+zero},{"x"},scalar); },2);
#ifdef PENTA_HAVE_FLINT
    ScalarContext multiple;
    const auto result=run(multiple,"rational_field",{"(x*x-y*y)/(x-y)","1/(x*y)+1/x","(x+y)/(2*(x+y)*y)","0"},
                          {"x","y"},dimensions);
    check(equal(multiple,result["entries"][0],"x+y")&&
          equal(multiple,result["fractions"][1]["numerator"],"1+y")&&
          equal(multiple,result["fractions"][1]["denominator"],"x*y")&&
          equal(multiple,result["fractions"][2]["numerator"],"1/2")&&
          equal(multiple,result["fractions"][2]["denominator"],"y")&&
          equal(multiple,result["fractions"][3]["denominator"],"1"),"multivariate exact cofactors are wrong");
    multiple.checkConditions({{"x",2},{"y",3}});
    rejects([&] { multiple.checkConditions({{"x",2},{"y",2}}); },2);
#else
    rejects([&] { (void)run(c,"rational_field",{"x+y"},{"x","y"},scalar); },4);
#endif
}

void testMultivariateFactorization() {
    const json variables = {"x","y","z"};
    const json input = {"(-5/6)*(x+y)^3*(x*y+z)^2*(y+z)"};
    ScalarContext control;
    rejects([&] { (void)run(control, "polynomial_factor", {"0"}, variables); }, 1);
    rejects([&] { (void)run(control, "polynomial_factor", {"(x+y)^33"}, variables); }, 7);
    const auto constant = run(control, "polynomial_factor", {"-3/7"}, variables);
    check(constant["factor_count"] == 0 && constant["unit"] == "-3/7", "Constant factorization lost its unit.");
#ifdef PENTA_HAVE_FLINT
    const auto verify = [&](std::string_view action, std::string_view order) {
        ScalarContext context;
        const auto factored = run(context, std::string(action), input, variables, {{"order",order}});
        check(factored["factor_count"] == 3 &&
              factored["multiplicities"] == json({1,2,3}) &&
              factored["evidence"] == "exact_factor_product_checked",
              "Multivariate factors have incorrect multiplicities or verification evidence.");
        check(equal(context, factored["entries"][0], "y+z") &&
              equal(context, factored["entries"][1], "x*y+z") &&
              equal(context, factored["entries"][2], "x+y"),
              "Multivariate factorization lost its normalized factors.");
        const auto unit = context.parse(factored["unit"].get<std::string>());
        auto rebuilt = unit;
        for (std::size_t i = 0; i < factored["entries"].size(); ++i)
            rebuilt = context.mul(rebuilt, context.pow(context.parse(stringAt(factored["entries"][i])),
                                                      factored["multiplicities"][i].get<int>()));
        check(context.isZero(context.expand(context.sub(rebuilt, context.parse(stringAt(input[0]))))),
              "An independently reconstructed factor product does not agree with the input.");
    };
    verify("polynomial_factor", "lex");
    verify("polynomial_squarefree", "grevlex");

    ScalarContext order;
    const auto normalized = run(order, "polynomial_factor", {"(2*x-3*y^2)^2*(x+1)"}, variables,
                                {{"order","grevlex"}});
    check(normalized["unit"] == "9" && equal(order, normalized["entries"][1], "y^2-2*x/3"),
          "The exact scale of a non-lex leading term must follow the selected order.");

    ScalarContext grouping;
    const auto squareFree = run(grouping, "polynomial_squarefree", {"(x+y)^2*(x-y)^2"}, variables);
    check(squareFree["factor_count"] == 1 && squareFree["multiplicities"] == json({2}) &&
          equal(grouping, squareFree["entries"][0], "x^2-y^2"),
          "Square-free decomposition must group factors of equal multiplicity.");

    ScalarContext gcd;
    const auto common = run(gcd, "polynomial_gcd", {"4*(x+y)*(x+z)"}, variables,
                            {{"rhs",{"-3*(x+y)*(y+z)"}}});
    check(equal(gcd, common["entries"][0], "x+y") &&
          equal(gcd, common["left_cofactor"], "4*(x+z)") &&
          equal(gcd, common["right_cofactor"], "-3*(y+z)") &&
          common["evidence"] == "exact_cofactors_checked", "Exact multivariate GCD omitted valid cofactors.");
#else
    rejects([&] { (void)run(control, "polynomial_factor", input, variables); }, 4);
    rejects([&] { (void)run(control, "polynomial_squarefree", input, variables); }, 4);
    rejects([&] { (void)run(control, "polynomial_gcd", {"x","y"}, variables); }, 4);
#endif
}

void testRationalMatrix() {
    ScalarContext c;
    const auto result=run(c,"rational_matrix",{"x","1","0","x+1"},{"x"},
                          {{"rows",2},{"columns",2},{"rhs",{"1","x+1"}}});
    check(result["rank"]==2&&result["solution_kind"]=="unique","rational matrix rank or solution is wrong");
    const auto& solution=result["matrices"]["particular"];
    check(equal(c,solution["entries"][0],"0")&&equal(c,solution["entries"][1],"1")&&
          !solution["conditions"].empty(),"parametric solution or pivot guards are missing");
    c.checkConditions({{"x",2}});
    rejects([&] { c.checkConditions({{"x",0}}); },2);
    rejects([&] { c.checkConditions({{"x",-1}}); },2);
    ScalarContext singular;
    const auto inconsistent=run(singular,"rational_matrix",{"0"},{"x"},
                                 {{"rows",1},{"columns",1},{"rhs",{"x"}}});
    check(inconsistent["rank"]==0&&inconsistent["solution_kind"]=="inconsistent",
          "parametric inconsistency witness is wrong");
    rejects([&] { singular.checkConditions({{"x",0}}); },2);
}

void testIdeals() {
    ScalarContext c;
    const json generators = {"x*y-1", "y^2-x"};
    const auto reduced = run(c, "ideal_reduce", {"x^3-1"}, {"x", "y"}, {{"rhs", generators}});
    check(reduced["member"] == true && equal(c, reduced["entries"][0], "0"), "failed ideal membership");
    auto certificate = c.integer(0);
    for (std::size_t i = 0; i < generators.size(); ++i) {
        certificate = c.add(certificate, c.mul(c.parse(stringAt(generators[i])),
                                               c.parse(stringAt(reduced["quotients"][i]))));
    }
    check(c.isZero(c.expand(c.sub(certificate, c.parse("x^3-1")))), "reported original-ideal certificate is invalid");
    const auto nonmember = run(c, "ideal_reduce", {"x"}, {"x", "y"}, {{"rhs", generators}, {"order", "grevlex"}});
    check(nonmember["member"] == false, "reported nonmember as an ideal member");
    const auto projected = run(c, "groebner", {"x*y-1"}, {"y", "x"}, {{"eliminate", 1}});
    check(projected["entries"].empty() && projected["projection_scope"].is_string(),
          "xy=1 projection must report only closure information");
    rejects([&] { (void)run(c, "groebner", {"x*y-1"}, {"x", "y"}, {{"eliminate", 1}, {"order", "grlex"}}); }, 1);
    const auto saturated = run(c, "ideal_saturate", {"x*y"}, {"t", "x", "y"}, {{"rhs", {"x"}}});
    bool recoveredY = false;
    for (const auto& entry : saturated["entries"]) {
        check(!c.symbols(c.parse(stringAt(entry))).contains("t"), "auxiliary symbol survived elimination");
        recoveredY = recoveredY || equal(c, entry, "y");
    }
    check(recoveredY && equal(c, saturated["excluded_denominator"], "x"), "saturation lost y or its exclusion");
}

void testRootIsolation() {
    using Rational = boost::multiprecision::cpp_rational;
    ScalarContext c;
    const auto all = run(c, "polynomial_isolate_real", {"x*(x^2-2)^2"}, {"x"}, {{"bits", 18}});
    check(all["real_root_count"] == 3, "incorrect count of distinct real roots");
    const auto& intervals = all["root_intervals"];
    const auto bound = [](const json& root, const char* key) { return Rational(stringAt(root.at(key))); };
    Rational previous = -4;
    for (std::size_t i = 0; i < intervals.size(); ++i) {
        const auto lower = bound(intervals[i], "left"), upper = bound(intervals[i], "right");
        check(previous < lower && lower < upper && upper - lower <= Rational(1) / (1 << 18),
              "isolating intervals overlap or miss the requested width");
        check(intervals[i]["multiplicity"] == (i == 1 ? 1 : 2), "a root multiplicity is incorrect");
        if (i == 1) check(lower < 0 && upper > 0, "zero root was lost at a midpoint");
        else check((lower*lower-2)*(upper*upper-2) < 0, "sqrt(2) isolation fails exact sign comparison");
        previous = upper;
    }
    check(run(c, "polynomial_isolate_real", {"x^2+1"})["root_intervals"].empty(), "complex roots included in real isolation");
    check(run(c, "polynomial_isolate_real", {"7"})["root_intervals"].empty(), "nonzero constant has a real root");
    rejects([&] { (void)run(c, "polynomial_isolate_real", {"0"}); }, 1);
}

void testFirstIntegrals() {
    ScalarContext c;
    const json vars = {"x", "y", "z", "w", "v"};
    const json system = {"-y", "x", "-w", "z", "v"};
    const auto basis = run(c, "first_integrals", system, vars, {{"degree", 2}});
    check(basis["ansatz_size"] == 20 && basis["rank"] == 16 && basis["nullity"] == 4,
          "wrong five-state degree-two first integral space");
    for (const auto& entry : basis["entries"]) {
        const auto function = c.parse(stringAt(entry));
        auto derivative = c.integer(0);
        for (std::size_t i = 0; i < vars.size(); ++i)
            derivative = c.add(derivative, c.mul(c.diff(function, stringAt(vars[i])), c.parse(stringAt(system[i]))));
        check(c.isZero(c.expand(derivative)), "reported five-state integral fails native scalar derivative verification");
    }
    const auto empty = run(c, "first_integrals", {"x"}, {"x"}, {{"degree", 2}});
    check(empty["entries"].empty() && empty["rank"] == 2, "x'=x has no nonconstant polynomial integral");
    std::vector<std::string> affineQuadratic;
    for (std::size_t s = 0; s < vars.size(); ++s) {
        std::string field = std::to_string(s + 1);
        for (std::size_t i = 0; i < vars.size(); ++i) {
            const auto xi = stringAt(vars[i]);
            field += '+' + std::to_string(2 + (s + i) % 17) + '*' + xi;
            for (std::size_t j = i; j < vars.size(); ++j)
                field += '+' + std::to_string(2 + (s * (i + 3) + j * j) % 23) + '*' + xi + '*' + stringAt(vars[j]);
        }
        affineQuadratic.push_back(std::move(field));
    }
    const auto broad = run(c, "first_integrals", affineQuadratic, vars, {{"degree", 2}});
    check(broad["equations"] == 56 && broad["ansatz_size"] == 20 &&
          broad["rank"].get<std::size_t>() + broad["nullity"].get<std::size_t>() == 20,
          "the 56-equation/20-unknown first integral system was not generated and solved");
}

void testDiscoveryCertificates() {
    ScalarContext c;
    const auto darboux = run(c, "verify_darboux", {"x", "-y"}, {"x", "y"}, {{"rhs", {"x*y^2", "-1"}}});
    check(darboux["verified"] == true && equal(c, darboux["entries"][0], "0"), "wrong Darboux certificate");
    const auto incorrect = run(c, "verify_darboux", {"x", "-y"}, {"x", "y"}, {{"rhs", {"x*y^2", "1"}}});
    check(incorrect["verified"] == false && equal(c, incorrect["entries"][0], "-2*x*y^2"),
          "nonzero Darboux residual was lost");
    const auto rational = run(c, "verify_rational_integral", {"x", "y"}, {"x", "y"}, {{"rhs", {"x", "y"}}});
    check(rational["verified"] == true, "x/y is a first integral of the scaling flow");
    c.checkConditions({{"y", 2}});
    rejects([&] { c.checkConditions({{"y", 0}}); }, 2);
    const auto noninvariant = run(c, "verify_invariant_ideal", {"1"}, {"x"}, {{"rhs", {"x^2"}}});
    check(noninvariant["ideal_preserved"] == false && equal(c, noninvariant["entries"][0], "2*x") &&
          noninvariant["verification"] == "unknown", "singular tangency was incorrectly certified");
    const auto invariant = run(c, "verify_invariant_ideal", {"x"}, {"x"}, {{"rhs", {"x^2"}}});
    check(invariant["ideal_preserved"] == true && equal(c, invariant["membership_certificates"][0][0], "2"),
          "expected exact constraint-ideal certificate");
}


void testParameterCases() {
    ScalarContext c;
    const auto linear = run(c, "linear_cases", {"a", "b"}, {"a", "b"});
    check(linear["cases"].size() == 3 && linear["cases"][0]["root_set"] == "finite" &&
          linear["cases"][1]["root_set"] == "empty" && linear["cases"][2]["root_set"] == "all_real",
          "all three linear coefficient branches are required");
    const auto checkQuadratic = [&](json coefficients, unsigned count, unsigned multiplicity) {
        const auto exact = run(c, "quadratic_cases", {"a", "b", "c"}, {"a", "b", "c"},
                               {{"rhs", std::move(coefficients)}});
        check(exact["cases"].size() == 1 && exact["specialized"] == true &&
              exact["cases"][0]["distinct_real_roots"] == count,
              "quadratic rational specialization selected the wrong root count");
        if (count)
            check(exact["cases"][0]["multiplicity"] == multiplicity, "quadratic multiplicity was lost");
    };
    const auto quadratic = run(c, "quadratic_cases", {"a", "b", "c"}, {"a", "b", "c"});
    check(quadratic["cases"].size() == 6 && equal(c, quadratic["entries"][3], "b^2-4*a*c"),
          "quadratic classification omitted coefficient drops or the discriminant");
    checkQuadratic({"1", "0", "-1"}, 2, 1);
    checkQuadratic({"1", "2", "1"}, 1, 2);
    checkQuadratic({"1", "0", "1"}, 0, 0);
    checkQuadratic({"0", "2", "1"}, 1, 1);
    checkQuadratic({"0", "0", "1"}, 0, 0);
    const auto every = run(c, "quadratic_cases", {"0", "0", "0"}, {"a"});
    check(every["cases"].size() == 1 && every["cases"][0]["root_set"] == "all_real",
          "the identically zero polynomial must have an infinite real root set");
    rejects([&] { (void)run(c, "quadratic_cases", {"a", "0", "0"}, {"a"}, {{"rhs", {"a"}}}); }, 1);
}

void testDiagonalCases() {
    ScalarContext c;
    const json variables = {"x", "y", "a", "b"};
    constexpr auto action = "diagonal_first_integral_cases";
    const auto answer = run(c, action, {"a", "b"}, variables, {{"state_count", 2}, {"degree", 2}});
    check(answer["cases"].size() == 5, "affine branch consistency retained impossible intersections or lost lines");
    std::vector<std::size_t> dimensions;
    for (const auto& branch : answer["cases"]) dimensions.push_back(branch["nullity"].get<std::size_t>());
    std::sort(dimensions.begin(), dimensions.end());
    check(dimensions == std::vector<std::size_t>({0, 1, 2, 2, 5}), "wrong exceptional dimensions");
    const auto resonant = run(c, action, {"a", "b"}, variables, {{"state_count", 2}, {"rhs", {"1/3", "-1/3"}}});
    check(resonant["cases"].size() == 1 && resonant["cases"][0]["nullity"] == 1,
          "selected first-integral resonance at exact non-binary parameters was dropped");
    const auto row = resonant["cases"][0]["basis_rows"][0].get<std::size_t>();
    check(equal(c, resonant["entries"][row - 1], "x*y"), "the exceptional integral was not recovered");
    const auto affine = run(c, action, {"a", "a+1"}, {"x", "y", "a"}, {{"state_count", 2}});
    check(affine["cases"].size() == 4, "distinct affine exceptional points were merged or treated as intersecting");
    rejects([&] { (void)run(c, action, {"a*x", "b"}, variables, {{"state_count", 2}}); }, 1);
}

void testBoundedDiscovery() {
    ScalarContext c;
    const auto commuting = run(c, "commuting_fields", {"2*x", "3*y"}, {"x", "y"}, {{"degree", 1}});
    check(commuting["rows"] == 2 && commuting["columns"] == 2 && commuting["flow_basis_column"] == 1 &&
          commuting["additional_dimension"] == 1 && equal(c, commuting["entries"][0], "2*x") &&
          equal(c, commuting["entries"][2], "3*y"), "commuting search lost the distinct additional field or the flow basis");
    const auto gx = c.parse(stringAt(commuting["entries"][1]));
    const auto gy = c.parse(stringAt(commuting["entries"][3]));
    const auto lie = [&](const auto& g) {
        return c.add(c.mul(c.diff(g, "x"), c.parse("2*x")), c.mul(c.diff(g, "y"), c.parse("3*y")));
    };
    check(c.isZero(c.expand(c.sub(lie(gx), c.mul(c.integer(2), gx)))) &&
          c.isZero(c.expand(c.sub(lie(gy), c.mul(c.integer(3), gy)))),
          "the additional commuting field fails independent residual verification");
    check(!c.isZero(c.expand(c.sub(c.mul(c.parse("2*x"), gy), c.mul(c.parse("3*y"), gx)))),
          "the planted example must give a genuinely new local direction away from the axes");
    const auto none = run(c, "commuting_fields", {"x"}, {"x"}, {{"degree", 0}});
    check(none["columns"] == 0 && none["flow_basis_column"].is_null(),
          "an out-of-scope flow should not be reported as a constant symmetry");

    const auto darboux = run(c, "darboux_search", {"x^2", "x*y"}, {"x", "y"});
    check(darboux["coverage"] == "partial" && darboux["families"].size() == 2 &&
          darboux["families"][1]["dimension_modulo_constants"] == 2 && darboux["rows"] == 2,
          "automatic search failed to recover the full family with cofactor x or overstated coverage");
    const auto& ratio = darboux["rational_integrals"].at(0);
    check(equal(c, ratio["numerator"], "y") && equal(c, ratio["denominator"], "x") &&
          ratio["conditions"][0]["relation"] == "nonzero" && ratio["verified"] == true,
          "the verified y/x first integral or its excluded set is missing");
    const auto supplied = run(c, "darboux_search", {"(x+y)^2", "0"}, {"x", "y"}, {{"rhs", {"x+y"}}});
    check(supplied["coverage"] == "complete_within_stated_domain_or_search_class" && supplied["rows"] == 1 &&
          equal(c, supplied["entries"][0], "x+y"), "fixed-cofactor search missed a non-coordinate invariant line");
}


void testAffineFlowEquivalence() {
    ScalarContext c;
    constexpr auto action = "verify_affine_flow";
    const json transform = {"2", "1", "1", "1", "1", "-1", "3/2"};
    const auto exact = run(c, action, {"x", "2*y", "(9-3*y)/2", "(6*x+9*y-15)/2"}, {"x", "y"},
                           {{"rhs", transform}});
    check(exact["verified"] == true && exact["transform"]["time_scale"] == "3/2" &&
          exact["transform"]["determinant"] == "1" && exact["algebra_equivalence"] == "unchecked" &&
          equal(c, exact["entries"][0], "0") && equal(c, exact["entries"][1], "0"),
          "the exact affine, translated and time-rescaled pair failed its certificate");
    const auto nearby = run(c, action, {"x", "2*y", "(9-3*y)/2+x^2", "(6*x+9*y-15)/2"}, {"x", "y"},
                            {{"rhs", transform}});
    check(nearby["verified"] == false && equal(c, nearby["entries"][0], "2*x^2") &&
          equal(c, nearby["entries"][1], "x^2"), "a nearby inequivalent supplied transform lost its exact residual");
    const auto parametric = run(c, action, {"a*x", "3*a*(x+1)/2"}, {"x", "a"},
                                {{"state_count", 1}, {"rhs", {"2", "2", "3/2"}}});
    check(parametric["verified"] == true, "a shared symbolic parameter was incorrectly transformed as a state");
    rejects([&] { (void)run(c, action, {"x", "x"}, {"x"}, {{"rhs", {"0", "0", "1"}}}); }, 1);
    rejects([&] { (void)run(c, action, {"x", "-x"}, {"x"}, {{"rhs", {"1", "0", "-1"}}}); }, 1);
    ScalarContext conditional;
    conditional.condition("nonzero", conditional.variable("x"));
    rejects([&] { (void)run(conditional, action, {"x", "x+1"}, {"x"}, {{"rhs", {"1", "1", "1"}}}); }, 1);
}


void testAuxiliaryTrajectory() {
    ScalarContext c;
    constexpr auto action = "verify_auxiliary_trajectory";
    const json names = {"x", "y", "z", "p", "s", "c", "d", "m"};
    const json field = {"y*z", "-x*z", "-m*x*y", "-p^2*y*z+x^2+y^2-1"};
    const json data = {"c*d", "-s*d", "-m*s*c",
                       "s^2+c^2-1", "d^2+m*s^2-1",
                       "s", "c", "d", "1/(2+s)",
                       "0", "1", "1", "0", "1", "1", "1/2"};
    json parameters{{"state_count", 4}, {"aux_count", 3}, {"relation_count", 2}, {"rhs", data}};
    const auto exact = run(c, action, field, names, parameters);
    check(exact["verified"] == true && exact["ideal_preserved"] == true &&
          exact["initial_states_satisfied"] == true && exact["initial_relations_satisfied"] == true &&
          exact["ode_residuals_in_ideal"] == true &&
          equal(c, exact["trajectory"][3]["denominator"], "2+s") &&
          !exact["trajectory_domain"].empty(),
          "the Jacobi rational trajectory, its exact initial conditions, or its pole was lost");
    for (const auto& residual : exact["entries"])
        check(equal(c, residual, "0"), "the constraint-reduced trajectory residual must be exactly zero");

    auto perturbed = field;
    perturbed[3] = "-p^2*y*z+x^2+y^2";
    const auto wrongField = run(c, action, perturbed, names, parameters);
    check(wrongField["verified"] == false && wrongField["ode_residuals_in_ideal"] == false,
          "a false auxiliary trajectory passed exact checking");
    parameters["rhs"].back() = "1/3";
    const auto wrongInitial = run(c, action, field, names, parameters);
    check(wrongInitial["verified"] == false && wrongInitial["initial_states_satisfied"] == false,
          "the rational ansatz was accepted on the wrong initial branch");
    ScalarContext pole;
    parameters["rhs"][8] = "1/s";
    const auto poles = run(pole, action, field, names, parameters);
    check(poles["verified"] == false && poles["initial_domain"] == "excluded" &&
          poles["ode_residuals_in_ideal"] == true, "vanishing ODE residual must not certify an initial pole");
}


void testWordDependencies() {
    ScalarContext c;
    constexpr auto action = "word_dependencies";
    const json variables = {"x", "y"};
    const json options{{"word_count", 3}, {"component_count", 2}, {"word_labels", "(a*b)*q|a*(b*q)|different"}};
    const auto associative = run(c, action, {"x*y", "x*y", "0", "x^2", "x^2", "y^2"}, variables, options);
    check(associative["rows"] == 3 && associative["columns"] == 1 && associative["rank"] == 2 &&
          associative["independent_words"] == json({1, 3}) &&
          equal(c, associative["entries"][0], "-1") && equal(c, associative["entries"][1], "1") &&
          equal(c, associative["entries"][2], "0"), "coincident bracketings must have the exact difference relation");
    check(associative["word_labels"][0] == "(a*b)*q" && associative["word_labels"][1] == "a*(b*q)" &&
          associative["component_map_entries"].size() == 6, "ordered word labels or lowered component maps were lost");
    const auto differing = run(c, action, {"x*y", "-x*y", "0", "x^2", "-x^2", "y^2"}, variables, options);
    check(differing["rank"] == 2 && equal(c, differing["entries"][0], "1") &&
          equal(c, differing["entries"][1], "1"), "opposite bracketings have the sum relation, not the difference");
    const auto independent = run(c, action, {"x^2", "x*y", "x"}, variables, {{"word_count", 3}, {"component_count", 1}});
    check(independent["nullity"] == 0 && independent["independent_words"] == json({1, 2, 3}),
          "distinct polynomial terms must not acquire a spurious dictionary relation");
    const auto zero = run(c, action, {"0", "0"}, variables, {{"word_count", 2}, {"component_count", 1}});
    check(zero["rank"] == 0 && zero["nullity"] == 2, "the zero dictionary must retain its entire nullspace");
    rejects([&] { (void)run(c, action, {"x*y"}, variables, options); }, 1);
}

void testRationalSystemCases() {
    constexpr auto action = "rational_system_cases";
    const json operands = {"(x^2-2)/(x-1)", "0", "(x-3)/(x-3)", "0", "(x^2-2)/(x+1)", "0"};
    const json parameters = {"x"};
    json settings = {{"rows", 2}, {"columns", 2}, {"augmented", 1}};
    ScalarContext general;
    const auto report = run(general, action, operands, parameters, settings);
    check(report["generic_rank"] == 2 && report["specialized_rank"] == -1 &&
          report["case_count"] == 2 && report["verification"] == "exact_determinantal_certificates",
          "Rational matrix requires a generic branch and a proven real exception.");
    check(report["cases"][0]["system"] == "consistent" && report["cases"][0]["feasibility"] == "proved_nonempty" &&
          report["cases"][1]["rank"] == 0 && report["cases"][1]["system"] == "inconsistent" &&
          report["cases"][1]["feasibility"] == "proved_nonempty",
          "The rank-zero stratum at sqrt(2) and minus sqrt(2) must be inconsistent.");
    check(report["input_domain"].size() == 3 &&
          equal(general, report["row_multipliers"]["entries"][0], "x-1") &&
          equal(general, report["row_multipliers"]["entries"][1], "x+1"),
          "Source poles, cancellation exclusions and exact row scale were not retained.");

    settings["rhs"] = {"2"};
    ScalarContext interior;
    const auto solution = run(interior, action, operands, parameters, settings);
    check(solution["domain_status"] == "in_domain" && solution["specialized_rank"] == 2 &&
          solution["generic_rank"] == -1 && solution["case_count"] == 1 &&
          equal(interior, solution["entries"][0], "1/2") && equal(interior, solution["entries"][1], "0"),
          "Specialization must solve the original rational system exactly.");

    for (const auto* exclusion : {"-1", "1", "3"}) {
        settings["rhs"] = {exclusion};
        ScalarContext outside;
        const auto excluded = run(outside, action, operands, parameters, settings);
        check(excluded["domain_status"] == "excluded" &&
              excluded["case_count"] == 0 && excluded["specialized_rank"] == -1,
              "A pole or cancelled denominator must take precedence over the rank analysis.");
    }

    ScalarContext excludedRoot;
    const auto noDrop = run(excludedRoot, action, {"(x^2-2)^2/(x^2-2)"}, parameters,
                            {{"rows", 1}, {"columns", 1}});
    check(noDrop["generic_rank"] == 1 && noDrop["case_count"] == 1,
          "A real rank drop at a cancelled denominator is outside the domain.");

    ScalarContext sharedDenominator;
    const auto reducedScale = run(sharedDenominator, action, {"1/x", "1/(x^2)"}, parameters,
                                  {{"rows", 1}, {"columns", 2}});
    check(equal(sharedDenominator, reducedScale["row_multipliers"]["entries"][0], "x^2"),
          "Row denominators must be combined by a least common multiple.");

    ScalarContext unsupported;
    rejects([&] { (void)run(unsupported, action, {"x/y"}, {"x","y","z","t","w"}, {{"rows",1},{"columns",1}}); }, 1);
    rejects([&] { (void)run(unsupported, action, {"1/(x^2-(x+1)*(x-1)-1)"}, parameters, {{"rows",1},{"columns",1}}); }, 2);
}

void testMultivariateRationalSystemCases() {
    constexpr auto action = "rational_system_cases";
#ifndef PENTA_HAVE_FLINT
    ScalarContext missingBackend;
    rejects([&] { (void)run(missingBackend, action, {"x/y"}, {"x","y"},
                            {{"rows",1},{"columns",1}}); }, 4);
#else
    const json entries = {"x/(x+y)", "0", "(y-3)/(y-3)", "0", "y/(x-y)", "0"};
    const json variables = {"x", "y"};
    const json settings = {{"rows",2},{"columns",2},{"augmented",1},{"order","grevlex"}};
    ScalarContext context;
    const auto loci = run(context, action, entries, variables, settings);
    check(loci["generic_rank"] == 2 && loci["specialized_rank"] == -1 &&
          loci["case_count"] == 3 && loci["unresolved_feasibility_count"] == 0 &&
          loci["verification"] == "exact_determinantal_certificates",
          "The multivariate rational matrix must produce complete rank certificates on its domain.");
    check(loci["coefficient_domain"] == "Q(parameters)" && loci["input_domain"].size() == 3,
          "Rational matrix domain lost a source pole after cancellation.");
    std::size_t consistentRankOne = 0, inconsistentRankOne = 0;
    for (const auto& branch : loci["cases"]) {
        check(branch["rank"] != 0, "An impossible affine rank-zero locus must be suppressed.");
        if (branch["rank"] != 1) continue;
        check(branch["feasibility"] == "proved_nonempty", "One rank-one locus must be proved nonempty.");
        if (branch["system"] == "consistent") ++consistentRankOne;
        if (branch["system"] == "inconsistent") ++inconsistentRankOne;
    }
    check(consistentRankOne==1 && inconsistentRankOne==1,
          "Rank-one compatibility conditions were not checked against the original right hand side.");

    const auto at = [&](const char* x, const char* y) {
        auto options = settings;
        options["rhs"] = {x,y};
        ScalarContext isolated;
        return run(isolated, action, entries, variables, options);
    };
    const auto regular = at("2","1");
    ScalarContext values;
    check(regular["specialized_rank"]==2 && equal(values,regular["entries"][0],"3/2") &&
          equal(values,regular["entries"][1],"0"),"Direct specialization failed the exact augmented solve.");
    const auto consistent = at("2","0");
    check(consistent["specialized_rank"] == 1 && consistent["cases"][0]["system"] == "consistent" &&
          consistent["columns"] == 2 && equal(values,consistent["entries"][0],"0") &&
          equal(values,consistent["entries"][1],"1") && equal(values,consistent["entries"][2],"1") &&
          equal(values,consistent["entries"][3],"0"),"Rank drop lost the normalized kernel or particular solution.");
    const auto inconsistent = at("0","1");
    check(inconsistent["specialized_rank"] == 1 && inconsistent["cases"][0]["system"] == "inconsistent",
          "Exact specialization did not identify the inconsistent rank-one point.");
    for (const auto point : {std::array<const char*, 2>{"2","2"}, {"2","-2"}, {"1","3"}}) {
        const auto excluded = at(point[0],point[1]);
        check(excluded["domain_status"]=="excluded" && excluded["case_count"]==0,
              "An excluded original denominator was reused for rank analysis.");
    }

    ScalarContext shared;
    const auto sharedFactor = run(shared, action, {"1/(x+y)", "1/(x+y)^2"}, variables,
                                  {{"rows",1},{"columns",2}});
    check(equal(values,sharedFactor["row_multipliers"]["entries"][0],"(x+y)^2"),
          "Multivariate row clearing did not share denominator factors.");

    ScalarContext affine;
    const auto remote = run(affine, action, {"(x-13)/(x+y)"}, variables, {{"rows",1},{"columns",1}});
    check(remote["cases"][1]["feasibility_evidence"] == "exact_rational_witness" &&
          remote["cases"][1]["rational_witness"][0]=="13",
          "Affinely reduced feasibility failed to witness a rank drop away from the probe origin.");

    ScalarContext nonlinear;
    const auto unresolved = run(nonlinear, action, {"x^8+y^8+1"}, variables, {{"rows",1},{"columns",1}});
    check(unresolved["case_count"] == 2 && unresolved["unresolved_feasibility_count"] == 1 &&
          unresolved["cases"][1]["feasibility"] == "unresolved",
          "The rank formula must preserve a nonlinear locus if its feasibility is not decided.");

    ScalarContext positive;
    const auto strictlyPositive=run(positive,action,{"x^2+y^2+1"},variables,{{"rows",1},{"columns",1}});
    check(strictlyPositive.at("case_count")==1&&strictlyPositive.at("unresolved_feasibility_count")==0,
        "A positive quadratic was allowed to retain an impossible rank-zero branch.");

    ScalarContext bivariate;
    const auto independent=run(bivariate,action,{"x^2-2","y^2-3","1"},variables,
        {{"rows",1},{"columns",2},{"augmented",1}});
    bool isolatedRank=false;
    for(const auto& branch:independent.at("cases")) {
        if(branch.at("rank")!=0)continue;
        check(branch.at("system")=="inconsistent"&&branch.at("feasibility")=="proved_nonempty"&&
              branch.at("feasibility_evidence")=="exact_projection_and_algebraic_lifting"&&
              branch.at("feasibility_certificate").at("witness").at("kind")=="bivariate_algebraic_tuple",
              "A bivariate algebraic rank-zero locus lost its incompatibility or exact feasibility witness.");
        isolatedRank=true;
    }
    check(isolatedRank,"An algebraic rank drop independent in both coordinates was omitted.");

    ScalarContext trivariate;
    const auto impossibleThree=run(trivariate,action,{"x^2+y^2+z^2+1"},{"x","y","z"},
                                   {{"rows",1},{"columns",1}});
    check(impossibleThree.at("case_count")==1&&impossibleThree.at("unresolved_feasibility_count")==0,
          "An impossible trivariate rank-zero branch was retained.");
    ScalarContext sphere;
    const auto sphereRank=run(sphere,action,{"x^2+y^2+z^2-2"},{"x","y","z"},
                              {{"rows",1},{"columns",1}});
    check(sphereRank.at("case_count")==2&&sphereRank.at("unresolved_feasibility_count")==0&&
          sphereRank.at("cases").at(1).at("feasibility_evidence")=="exact_quadratic_fibre_projection_and_lifting",
          "A trivariate rank sphere did not retain its exact feasibility certificate.");

    const auto testRankGraph=[&](const char* first,const char* right) {
        ScalarContext graph;
        return run(graph,action,{first,"y-x^3",right},variables,
                   {{"rows",1},{"columns",2},{"augmented",1}});
    };
    const auto real=testRankGraph("x^2-2","y-2*x");
    bool foundZero=false;
    for(const auto& branch:real.at("cases")) {
        if(branch.at("rank")!=0)continue;
        check(branch.at("system")=="consistent"&&branch.at("feasibility")=="proved_nonempty"&&
              branch.at("feasibility_evidence")=="exact_polynomial_graph_and_sturm_signs"&&
              branch.at("feasibility_certificate").at("witness").at("kind")=="isolated_algebraic_tuple",
              "A rank-zero locus only at irrational tuples lost its consistency witness.");
        foundZero=true;
    }
    check(foundZero,"The matrix theory omitted the real irrational rank-zero locus.");
    const auto noReal=testRankGraph("x^2+1","y-2*x");
    for(const auto& branch:noReal.at("cases"))
        check(branch.at("rank")!=0,"A rank-zero locus with no real points was retained.");
#endif
}

void testConditionalLinearSystems() {
    constexpr auto action = "linear_system_cases";
    ScalarContext diagonal;
    const auto cases = run(diagonal, action, {"a", "0", "0", "b"}, {"a", "b"},
                           {{"rows", 2}, {"columns", 2}});
    check(cases["cases"].size() == 4 && cases["coverage"] == "complete_for_declared_scope" &&
          cases["verification"] == "exact_determinantal_certificates",
          "diagonal parameters need one full-, two intermediate- and one zero-rank cases");
    std::vector<unsigned> ranks;
    for (const auto& branch : cases["cases"]) {
        ranks.push_back(branch["rank"].get<unsigned>());
        check(branch["feasibility"] == "proved_nonempty", "each diagonal branch should have an exact real witness");
    }
    check(ranks == std::vector<unsigned>({2, 1, 1, 0}), "wrong diagonal ranks");

    ScalarContext constantPivot;
    const auto dependent = run(constantPivot, action, {"a", "1", "a^2", "a"}, {"a"},
                               {{"rows", 2}, {"columns", 2}});
    check(dependent["cases"].size() == 1 && dependent["cases"][0]["rank"] == 1 &&
          dependent["cases"][0]["conditions"].empty() && dependent["cases"][0]["pivot_columns"] == json({2}) &&
          dependent["rows"] == 2 && dependent["columns"] == 1 &&
          equal(constantPivot, dependent["entries"][0], "1") && equal(constantPivot, dependent["entries"][1], "-a"),
          "a non-diagonal polynomial system needs a valid reusable nullspace column");

    ScalarContext symbolicAugmented;
    const json augmentedEntries = {"a", "1", "1", "a^2", "a", "b"};
    const json parameters = {"a", "b"};
    const json augmentedOptions = {{"rows", 2}, {"columns", 2}, {"augmented", 1}};
    const auto augmented = run(symbolicAugmented, action, augmentedEntries, parameters, augmentedOptions);
    check(augmented["cases"].size() == 2 && augmented["cases"][0]["system"] == "inconsistent" &&
          augmented["cases"][1]["system"] == "consistent" &&
          augmented["cases"][0]["nullity"] == 1 && augmented["cases"][1]["nullity"] == 1 &&
          !augmented["cases"][0].contains("particular_column") &&
          augmented["cases"][1]["particular_column"] == 2 &&
          equal(symbolicAugmented, augmented["cases"][1]["conditions"][0]["expression"], "a-b"),
          "compatibility must be classified on the actual residual-minor boundary");

    auto specializedOptions = augmentedOptions;
    specializedOptions["rhs"] = {"2", "2"};
    ScalarContext consistent;
    const auto specialized = run(consistent, action, augmentedEntries, parameters, specializedOptions);
    check(specialized["cases"].size() == 1 && specialized["cases"][0]["system"] == "consistent" &&
          specialized["cases"][0]["particular_denominator"] == "1" &&
          specialized["entries"].size() == 4 &&
          equal(consistent, specialized["entries"][0], "-1/2") && equal(consistent, specialized["entries"][1], "1/2") &&
          equal(consistent, specialized["entries"][2], "1") && equal(consistent, specialized["entries"][3], "0"),
          "specialization needs an exact normalized kernel and particular solution");
    ScalarContext direct;
    const auto directResult = run(direct, action, {"2", "1", "1", "4", "2", "2"}, parameters,
                                  specializedOptions);
    check(specialized["entries"] == directResult["entries"], "point specialization must agree with exact direct input");

    specializedOptions["rhs"] = {"2", "3"};
    ScalarContext inconsistent;
    const auto emptySystem = run(inconsistent, action, augmentedEntries, parameters, specializedOptions);
    check(emptySystem["cases"].size() == 1 && emptySystem["cases"][0]["system"] == "inconsistent" &&
          emptySystem["columns"] == 1,
          "an inconsistent specialized system retains its homogeneous kernel only");

    ScalarContext real;
    const auto strictlyPositive = run(real, action, {"a^2+1"}, {"a"}, {{"rows", 1}, {"columns", 1}});
    check(strictlyPositive["cases"].size() == 1 && strictlyPositive["cases"][0]["rank"] == 1,
          "Sturm feasibility must drop an impossible real zero branch");
    const auto irrational = run(real, action, {"a^2-2"}, {"a"}, {{"rows", 1}, {"columns", 1}});
    check(irrational["cases"].size() == 2 && irrational["cases"][1]["rank"] == 0 &&
          irrational["cases"][1]["feasibility"] == "proved_nonempty",
          "Sturm feasibility must retain an irrational rank-drop branch");

    ScalarContext domain;
    const auto restricted = run(domain, action, {"a/a"}, {"a"}, {{"rows", 1}, {"columns", 1}, {"rhs", {"0"}}});
    check(restricted["domain_status"] == "excluded" && restricted["cases"].empty() &&
          restricted["input_domain"][0]["relation"] == "nonzero",
          "symbolic cancellation must not erase an inherited denominator restriction");

    rejects([&] {
        (void)run(diagonal, action, {"1", "2", "3"}, {"a"}, {{"rows", 2}, {"columns", 2}});
    }, 1);
    rejects([&] {
        (void)run(diagonal, action, {"a*sqrt(2)"}, {"a"}, {{"rows", 1}, {"columns", 1}});
    }, 1);
}



void testExactFlowSearch() {
    ScalarContext context;
    const auto matched=executePolynomials(context,{{"entries",{"x","2*y","6*x","3*y"}},
        {"variables",{"x","y"}}},"search_flow_equivalence").value();
    check(matched.at("verified")==true && matched.at("entries")==json::array({"0","1","1","0"}) &&
        matched.at("transform").at("time_scale")=="3",
        "Failed to find an exact swapped flow and positive clock factor.");
    const auto reflected=executePolynomials(context,{{"entries",{"x+y","x-y","x-y","-x-y"}},
        {"variables",{"x","y"}},{"allow_signs",1}},"search_flow_equivalence").value();
    check(reflected.at("verified")==true && reflected.at("transform").at("time_scale")=="1",
        "Failed to find a reflected flow.");
    const auto truncated=executePolynomials(context,{{"entries",{"x","2*y","6*x","3*y"}},
        {"variables",{"x","y"}},{"max_candidates",1}},"search_flow_equivalence").value();
    check(truncated.at("status")=="resource_limit" && truncated.at("coverage")=="partial",
        "Budget exhaustion made an incorrect nonexistence claim.");
}

void testPlanarDarbouxLines() {
    constexpr auto action = "planar_darboux_lines";
    const json variables = {"x", "y"};
    ScalarContext radial;
    const auto family = run(radial, action, {"x^2", "x*y"}, variables);
    check(family["all_line_directions"] == true && family["families"][0]["basis_rows"] == json({1, 2}) &&
          family["families"][0]["projective_linear_family"] == true &&
          equal(radial, family["entries"][1], "x") && equal(radial, family["entries"][3], "x"),
          "the radial quadratic needs the entire projective line family");
    const auto& ratio = family["rational_integrals"][0];
    check(equal(radial, ratio["numerator"], "y") && equal(radial, ratio["denominator"], "x") &&
          ratio["verified"] == true && ratio["conditions"][0]["relation"] == "nonzero",
          "the radial representative y/x lost its exact identity or denominator guard");

    ScalarContext cubic;
    const auto complete = run(cubic, action, {"y^2", "-2*y^2/3+7*x*y/3-2*x^2/3"}, variables);
    check(complete["vertical_direction"] == false && complete["finite_slope_real_count"] == 3 &&
          complete["finite_rational_slopes"] == json({"-2", "1/3", "1"}) && complete["rows"] == 3,
          "the slope cubic must recover non-coordinate negative and fractional rational directions");
    check(equal(cubic, complete["entries"][0], "y+2*x") &&
          equal(cubic, complete["entries"][2], "y-x/3") &&
          equal(cubic, complete["entries"][4], "y-x"),
          "Darboux rows do not represent their reconstructed slopes");

    ScalarContext mixture;
    const auto irrational = run(mixture, action, {"y^2", "2*x*y"}, variables);
    check(irrational["finite_slope_real_count"] == 3 &&
          irrational["finite_rational_slopes"] == json({"0"}) && irrational["rows"] == 1,
          "irrational real slopes are counted but excluded from the rational line family");
    const auto tripleRoot = run(mixture, action, {"y^2", "0"}, variables);
    check(tripleRoot["finite_slope_real_count"] == 1 && tripleRoot["finite_rational_slopes"] == json({"0"}) &&
          tripleRoot["rows"] == 1 && equal(mixture, tripleRoot["entries"][1], "0"),
          "a triple slope root gives one verified zero-cofactor line");
    const auto noLines = run(mixture, action, {"y^2", "2*x^2"}, variables);
    check(noLines["finite_slope_real_count"] == 1 && noLines["rows"] == 0 &&
          noLines["finite_rational_slopes"].empty(), "an irreducible cubic must not fabricate a rational direction");
    check(noLines["integral_factors"].size() == 1 && noLines["integral_factors"][0]["degree"] == 3 &&
          noLines["rational_integrals"].size() == 1 &&
          equal(mixture, noLines["rational_integrals"][0]["numerator"], "y^3-2*x^3"),
          "irreducible cubic slope directions should yield a homogeneous rational polynomial integral");
    check(run(mixture, action, {"y^2", "2*x^2"}, variables, {{"integral_degree", 2}})["rational_integrals"].empty(),
          "weighted degree bounds apply to the homogenized irreducible factors");
    check(irrational["integral_factors"].size() == 2 &&
          equal(mixture, irrational["integral_factors"][1]["form"], "y^2-2*x^2"),
          "Algebraic quadratic slope directions must retain their irreducible rational factor.");

    ScalarContext vertical;
    const auto balanced = run(vertical, action, {"x^2", "-x*y"}, variables, {{"integral_degree", 2}});
    check(balanced["vertical_direction"] == true && balanced["rows"] == 2 &&
          balanced["rational_integrals"].size() == 1 &&
          equal(vertical, balanced["rational_integrals"][0]["numerator"], "x*y") &&
          equal(vertical, balanced["rational_integrals"][0]["denominator"], "1") &&
          balanced["rational_integrals"][0]["conditions"].empty(),
          "exact opposing cofactors must yield the product integral xy");
    check(run(vertical, action, {"x^2", "-x*y"}, variables, {{"integral_degree", 1}})["rational_integrals"].empty(),
          "integral search must enforce its numerator degree bound");

    ScalarContext affine;
    const auto shifts = run(affine, action, {"x^2", "x^2"}, variables);
    check(shifts["families"][0]["arbitrary_constant_shift"] == false &&
          shifts["families"][1]["arbitrary_constant_shift"] == true &&
          equal(affine, shifts["entries"][2], "y-x") && equal(affine, shifts["entries"][3], "0"),
          "constant shifts belong only to zero-cofactor affine families");
    const auto stationary = run(affine, action, {"0", "0"}, variables);
    check(stationary["all_line_directions"] == true && stationary["families"][0]["arbitrary_constant_shift"] == true,
          "the stationary field must retain all nonconstant affine forms");

    ScalarContext largeDenominator;
    const auto narrow = run(largeDenominator, action, {"x^2/1099511627776", "y^2"}, variables);
    check(narrow["finite_rational_slopes"] == json({"0", "1/1099511627776"}),
          "large rational denominator reconstruction must not round a tiny nonzero slope to zero");

    rejects([&] { (void)run(radial, action, {"x^2+x", "x*y"}, variables); }, 1);
    rejects([&] { (void)run(radial, action, {"x^2", "x*y"}, variables, {{"integral_degree", 13}}); }, 1);
}






void testPlanarMultipliers() {
    ScalarContext c;
    auto factors=run(c,"integrating_factors",{"x","-2*y"},{"x","y"},{{"degree",1}});
    check(factors["basis_count"]==1&&equal(c,factors["entries"].at(0),"x"),
          "The contracting linear flow must have integrating factor x.");
    check(factors["potential_count"]==1&&equal(c,factors["potentials"]["entries"].at(1),"x^2*y"),
          "The integrating factor must yield the global polynomial first integral x^2*y.");
    check(equal(c,factors["divergence"],"-1"),"The planar divergence is incorrect.");

    auto absent=run(c,"inverse_jacobi_multipliers",{"x","-2*y"},{"x","y"},{{"degree",1}});
    check(absent["basis_count"]==0&&absent["entries"].empty()&&absent["potential_count"]==0,
          "The bound-one search must exclude nonzero inverse Jacobi multipliers.");
    auto inverse=run(c,"inverse_jacobi_multipliers",{"x","-2*y"},{"x","y"},{{"degree",2}});
    check(inverse["basis_count"]==1&&equal(c,inverse["entries"].at(0),"x*y")&&inverse["potential_count"]==0,
          "The inverse Jacobi multiplier xy has no polynomial weighted field.");
    check(inverse["witnesses"].at(0)["nonzero"]["relation"]=="nonzero"&&
          equal(c,inverse["witnesses"].at(0)["nonzero"]["expression"],"x*y"),
          "Reciprocal evaluation must retain the multiplier's nonzero guard.");

    auto rationalPrimitive=run(c,"inverse_jacobi_multipliers",{"x","0"},{"x","y"},{{"degree",1}});
    check(rationalPrimitive["basis_count"]==1&&equal(c,rationalPrimitive["entries"].at(0),"x")&&
          rationalPrimitive["potential_count"]==1&&equal(c,rationalPrimitive["potentials"]["entries"].at(1),"y"),
          "The checked cancellation of x must yield the polynomial first integral y.");

    auto incompressible=run(c,"integrating_factors",{"y","-x"},{"x","y"},{{"degree",0}});
    check(incompressible["basis_count"]==1&&equal(c,incompressible["entries"].at(0),"1")&&
          equal(c,incompressible["potentials"]["entries"].at(1),"(x^2+y^2)/2"),
          "Divergence-free fields must admit a constant integrating factor.");
    auto family=run(c,"inverse_jacobi_multipliers",{"x","y"},{"x","y"},{{"degree",2}});
    check(family["basis_count"]==3&&family["witnesses"].size()==3,
          "The planar radial field has a three-dimensional quadratic multiplier space.");

    bool rejected=false;
    try {(void)run(c,"integrating_factors",{"x/x","1"},{"x","y"},{{"degree",2}});}
    catch(const Error& error){rejected=error.status==1;}
    check(rejected,"Original denominator restrictions must not be silently erased.");
}

void testRationalAnsatzMatching() {
    ScalarContext c;
    const auto identity=run(c,"match_rational_ansatz",{"1/(1+x)","x/(1+x)"},{"x"},
        {{"rows",1},{"columns",2},{"target",{"(2-3*x)/(1+x)"}}});
    check(identity["outcome"]=="unique_match"&&equal(c,identity["entries"].at(0),"2")&&
          equal(c,identity["entries"].at(1),"-3")&&!identity["domain_conditions"].empty(),
          "Exact rational coefficient matching must recover both weights and preserve domain exclusions.");

    ScalarContext dependentContext;
    const auto dependent=run(dependentContext,"match_rational_ansatz",{"1","x","1","x","1","x"},{"x"},
        {{"rows",1},{"columns",6},{"target",{"2-3*x"}},{"word_labels","AB|BA|AC|CA|BC|CB"}});
    check(dependent["outcome"]=="affine_family"&&dependent["rows"]==6&&dependent["columns"]==5&&
          dependent["free_count"]==4&&dependent["word_labels"].at(3)=="CA",
          "Redundant word columns must retain their identities and all free directions.");

    ScalarContext impossible;
    const auto miss=run(impossible,"match_rational_ansatz",{"1","x"},{"x"},
        {{"rows",1},{"columns",2},{"target",{"x^2"}}});
    check(miss["outcome"]=="inconsistent"&&miss["verification"]=="exact_inconsistency_verified"&&
          miss["rank"]==2&&miss["entries"].empty(),"An exact ansatz outside the dictionary span must be excluded.");

    ScalarContext circle;
    const auto quotient=run(circle,"match_rational_ansatz",{"s^2","c^2"},{"s","c"},
        {{"rows",1},{"columns",2},{"target",{"1"}},{"relations",{"s^2+c^2-1"}}});
    check(quotient["outcome"]=="unique_match"&&equal(circle,quotient["entries"].at(0),"1")&&
          equal(circle,quotient["entries"].at(1),"1"),"The auxiliary circle relation must be used in coefficient matching.");

    ScalarContext local;
    const auto restricted=run(local,"match_rational_ansatz",{"y"},{"x","y"},
        {{"rows",1},{"columns",1},{"target",{"1+(x/x-1)"}},{"relations",{"x*(y-1)"}}});
    check(restricted["outcome"]=="unique_match"&&equal(local,restricted["entries"].at(0),"1")&&
          !restricted["domain_conditions"].empty(),"Original cancelled poles must localize auxiliary relations.");

    bool rejected=false;
    try {
        ScalarContext zeroGuard;
        (void)run(zeroGuard,"match_rational_ansatz",{"1/x"},{"x"},
            {{"rows",1},{"columns",1},{"target",{"0"}},{"relations",{"x^2"}}});
    } catch(const Error& error){rejected=error.status==1;}
    check(rejected,"An excluded nilpotent auxiliary domain is not a successful coefficient match.");
}

void testItoCoordinateTransform() {
    ScalarContext c;
    constexpr auto action="ito_transform";
    const json input={{"source_state_count",2},{"noise_count",2},
        {"diffusion",{"x","1","y","2"}},{"map",{"x*y","x^2+y^2"}}};
    const auto report=run(c,action,{"0","0"},{"x","y"},input);
    const auto& matrices=report.at("matrices");
    const auto item=[&](const char* field,std::size_t index)->const json& {
        return matrices.at(field).at("entries").at(index);
    };
    check(report["verification"]=="exact_ito_chain_rule_checked"&&report["source_state_count"]==2&&
          equal(c,item("drift",0),"x*y+2")&&equal(c,item("drift",1),"x^2+y^2+5"),
          "Itô drift lost the off-diagonal or diagonal Hessian correction");
    check(equal(c,item("diffusion",0),"2*x*y")&&equal(c,item("diffusion",1),"y+2*x")&&
          equal(c,item("diffusion",2),"2*(x^2+y^2)")&&equal(c,item("diffusion",3),"2*x+4*y"),
          "Itô diffusion lost its Jacobian transport");
    check(equal(c,item("source_covariance",1),"x*y+2")&&
          equal(c,item("covariance",1),"4*x*y*(x^2+y^2)+(y+2*x)*(2*x+4*y)")&&
          equal(c,item("covariance",2),"4*x*y*(x^2+y^2)+(y+2*x)*(2*x+4*y)"),
          "Itô covariance failed the exact mixed-coordinate check");

    const auto linear=run(c,action,{"a*x","y"},{"x","y","a"},
        {{"source_state_count",2},{"noise_count",1},{"diffusion",{"1","2"}},{"map",{"x+2*y"}}});
    check(linear["target_state_count"]==1&&equal(c,linear["entries"][0],"a*x+2*y")&&
          equal(c,linear["matrices"]["ito_correction"]["entries"][0],"0")&&
          equal(c,linear["matrices"]["covariance"]["entries"][0],"25"),
          "Linear nonorthogonal Itô transport must use no Hessian and leave parameters fixed");

    rejects([&]{(void)run(c,action,{"0","0"},{"x","y"},
        {{"source_state_count",2},{"noise_count",2},{"diffusion",{"x","y"}},{"map",{"x*y"}}});},1);
    ScalarContext guarded;
    guarded.condition("nonzero",guarded.parse("x"));
    rejects([&]{(void)run(guarded,action,{"0","0"},{"x","y"},input);},1);
}

void testNondimensionalOde() {
    ScalarContext c;
    const auto report=run(c,"nondimensional_ode",{"-3*x^2"},{"x"},
        {{"state_scales",{"2"}},{"time_scale",{"1/6"}},{"initial_state",{"6"}},{"observations",{"x^2+1"}}});
    check(report["evidence"]=="exact_inverse_checked"&&equal(c,report["entries"][0],"-x^2")&&
          equal(c,report["initial_state"]["entries"][0],"3")&&
          equal(c,report["observations"]["entries"][0],"4*x^2+1"),"wrong exact scaling or observation");
    const auto coupled=run(c,"nondimensional_ode",{"x*y","1-x"},{"x","y"},
        {{"state_scales",{"2","3"}},{"time_scale",{"4"}}});
    check(equal(c,coupled["entries"][0],"12*x*y")&&equal(c,coupled["entries"][1],"4/3-8*x/3"),
          "incorrect coupled scaling");
    const auto boundary=run(c,"nondimensional_ode",{"-3*x^2"},{"x"},
        {{"state_scales",{"2"}},{"time_scale",{"1/6"}},{"boundary_left",{"xl"}},{"boundary_right",{"xr"}},
         {"boundary_clock",{"tl","tr"}},{"boundary_residuals",{"xl^2+xr+tr-tl-10"}},
         {"boundary_times",{"1","3"}}});
    check(boundary["boundary_evidence"]=="exact_endpoint_inverse_checked"&&
          equal(c,boundary["boundary_residuals"]["entries"][0],"4*xl^2+2*xr+(tr-tl)/6-10")&&
          equal(c,boundary["boundary_times"]["entries"][0],"6")&&equal(c,boundary["boundary_times"]["entries"][1],"18"),
          "boundary scaling must verify the exact state and time inverse");
    rejects([&]{(void)run(c,"nondimensional_ode",{"x"},{"x"},{{"state_scales",{"1"}},{"time_scale",{"1"}},
        {"boundary_left",{"xl"}},{"boundary_right",{"xl"}},{"boundary_residuals",{"xl"}}});},1);
    rejects([&]{(void)run(c,"nondimensional_ode",{"x"},{"x"},{{"state_scales",{"1"}},{"time_scale",{"1"}},
        {"boundary_times",{"0","1"}}});},1);
    ScalarContext guarded;
    guarded.condition("positive",guarded.parse("x-2"));
    const auto changed=run(guarded,"nondimensional_ode",{"x"},{"x"},
        {{"state_scales",{"2"}},{"time_scale",{"1"}},{"initial_state",{"2"}}});
    check(changed["physical_conditions"].size()==1&&changed["initial_domain_status"]=="excluded",
          "physical-domain provenance or the excluded initial point was lost");
    guarded.checkConditions({{"x",1.5}});
    rejects([&]{guarded.checkConditions({{"x",1.0}});},2);
    rejects([&]{(void)run(c,"nondimensional_ode",{"x"},{"x"},{{"state_scales",{"0"}},{"time_scale",{"1"}}});},1);
    rejects([&]{(void)run(c,"nondimensional_ode",{"x"},{"x"},{{"state_scales",{"1"}},{"time_scale",{"-1"}}});},1);
}

void testObservableEquation() {
    ScalarContext c;
    const auto relation=run(c,"observable_ode",{"x","x^2-y","y"},{"x","y"},{{"max_order",4}});
    check(relation["derivative_order"]==2&&relation["entries"]==json({"0","2","1"})&&
          relation["evidence"]=="exact_substitution_checked","wrong verified observable equation");
    const auto constant=run(c,"observable_ode",{"0","-3"},{"x"});
    check(constant["derivative_order"]==0&&equal(c,constant["entries"][0],"-3"),"constant observation failed");
    const auto affine=run(c,"observable_ode",{"1-x","x"},{"x"});
    check(affine["derivative_order"]==1&&equal(c,affine["entries"][0],"1")&&
          equal(c,affine["entries"][1],"-1"),"affine constant forcing was lost");
    const auto partial=executePolynomials(c,{{"entries",{"x^2","x"}},{"variables",{"x"}},{"max_order",4}},
                                           "observable_ode");
    check(partial&&partial->at("execution")=="partial"&&partial->at("searched_order")==4&&
          !partial->contains("entries"),"an unfinished observation search claimed a result");
    rejects([&]{(void)run(c,"observable_ode",{"1/x","x"},{"x"});},1);
    rejects([&]{(void)run(c,"observable_ode",{"x","x"},{"x"},{{"max_order",9}});},1);
}

void testOdeTaylor() {
    json nonautonomous={{"variables",{"x","y","t"}},{"entries",{"y","2*t"}},{"initial",{"4","-1"}},
                        {"non_autonomous",1},{"t0","1"},{"degree",5}};
    const auto compute=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"ode_taylor").value();
    };
    const auto result=compute(nonautonomous);
    check(result.at("verification")=="exact_residual_checked"&&result.at("verified_orders")==5&&
        result.at("entries")==json::array({"4","-1","1","1/3","0","0","-1","2","1","0","0","0"}),
        "Exact nonautonomous Taylor coefficients failed a shifted polynomial benchmark.");
    json autonomous={{"variables",{"x"}},{"entries",{"x^2"}},{"initial",{"1"}},{"degree",8}};
    const auto geometric=compute(autonomous);
    check(geometric.at("entries")==json::array({"1","1","1","1","1","1","1","1","1"}),
        "Exact nonlinear Taylor coefficients failed the geometric benchmark.");
    const json circular={{"variables",{"x","y"}},{"entries",{"-y","x"}},{"initial",{"1","0"}},
        {"degree",4},{"constraints",{"x^2+y^2-1","y^3","y^2"}}};
    const auto failed=compute(circular);
    check(failed.at("compatibility")=="incompatible"&&failed.at("first_failure_order")==2&&
          failed.at("first_failed_constraint")==3&&failed.at("constraint_residuals").at("entries").at(12)=="1",
          "Taylor constraint compatibility lost the exact higher-order obstruction.");
    auto compatible=circular;
    compatible["constraints"]={"x^2+y^2-1"};
    check(compute(compatible).at("compatibility")=="compatible_through_degree",
          "A locally conserved circle was rejected by the finite-order compatibility check.");
    auto shortPrefix=circular;
    shortPrefix["constraints"]={"y^2"};
    shortPrefix["degree"]=1;
    check(compute(shortPrefix).at("compatibility")=="compatible_through_degree",
          "A finite compatible prefix was reported as an exact incompatibility.");
    autonomous["entries"]={"1/x"};
    bool invalid=false;
    try{(void)compute(autonomous);}catch(const Error& error){invalid=error.status==1;}
    check(invalid,"A nonpolynomial ODE entered the polynomial Taylor route.");
}

void testLexicographicShapePosition() {
    const auto solve=[](json entries,json variables) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(variables)}},"shape_position").value();
    };
    const auto nonradical=solve({"u-v-1","v-t^2","(t-2)^2*(t^2+1)"},{"u","v","t"});
    check(nonradical.at("outcome")=="shape_position"&&nonradical.at("quotient_dimension")==4&&
          nonradical.at("distinct_complex_points")==3&&nonradical.at("distinct_real_points")==1&&
          nonradical.at("distinct_nonreal_points")==2&&nonradical.at("is_radical")==0,
          "Lex shape position did not distinguish quotient multiplicity and exact real/complex point counts.");
    check(nonradical.at("entries").size()==3&&nonradical.at("coordinate_polynomials").size()==2&&
          nonradical.at("ideal_certificates").at("shape_in_original").size()==3&&
          nonradical.at("ideal_certificates").at("original_in_shape").size()==3,
          "Both directions of the shape ideal certificate were not retained.");
    const auto radical=solve({"x-t","t*(t^2-1)"},{"x","t"});
    check(radical.at("is_radical")==1&&radical.at("distinct_real_points")==3,
          "An all-real radical ideal was misclassified.");
    const auto noReal=solve({"x-t","t^2+1"},{"x","t"});
    check(noReal.at("distinct_real_points")==0&&noReal.at("distinct_complex_points")==2,
          "Shape position counted complex-conjugate points as real.");
    const auto other=solve({"x^2-1","t^2-1"},{"x","t"});
    check(other.at("outcome")=="zero_dimensional_outside_shape"&&other.at("quotient_dimension")==4&&
          other.at("has_point_counts")==0,"Incorrect quotient dimension outside shape position.");
    check(solve({"x-t"},{"x","t"}).at("outcome")=="positive_dimensional",
          "A positive-dimensional ideal was assigned a finite degree.");
    const auto empty=solve({"x","x-1"},{"x","t"});
    check(empty.at("outcome")=="unit_ideal"&&empty.at("distinct_real_points")==0&&
          empty.at("unit_certificate").size()==2,"A unit ideal needs its exact inconsistency certificate.");
    bool rejected=false;
    try { (void)solve({"x/x-1","t^2-1"},{"x","t"}); }
    catch(const Error& failure) { rejected=failure.status==1; }
    check(rejected,"A cancelled source pole entered the polynomial shape classification.");
}

void testZeroDimensionalRadical() {
    const auto compute=[](json entries,json variables,json settings=json::object()) {
        ScalarContext context;
        settings["entries"]=std::move(entries);
        settings["variables"]=std::move(variables);
        return executePolynomials(context,settings,"zero_dimensional_radical").value();
    };
    const auto grid=compute({"(x^2-1)^2","y*(y^2+1)"},{"x","y"},{{"sign","x-1"}});
    check(grid.at("outcome")=="radical_certified"&&grid.at("quotient_dimension")==12&&
          grid.at("radical_dimension")==6&&grid.at("distinct_complex_points")==6&&
          grid.at("distinct_real_points")==2&&grid.at("distinct_nonreal_points")==4&&grid.at("is_radical")==0,
          "Mixed finite grid confused point counts with multiplicities.");
    check(grid.at("nilpotent_generators").size()==6&&grid.at("quotient_basis").size()==12&&
          grid.at("trace_certificate").at("form").at("entries").at(0)=="12"&&
          grid.at("has_sign_counts")==1&&grid.at("positive_points")==0&&
          grid.at("negative_points")==1&&grid.at("zero_points")==1,
          "The nilpotent witnesses, identity trace or exact sign counts were lost.");
    ScalarContext c;
    const auto radical=grid.at("entries").get<std::vector<std::string>>();
    check(run(c,"ideal_reduce",{"x^2-1"},{"x","y"},{{"rhs",radical}}).at("member")==true,
          "The independently known radical generator is missing.");
    const auto allReal=compute({"x^2-1","y^2-1"},{"x","y"},{{"sign","x"}});
    check(allReal.at("is_radical")==1&&allReal.at("quotient_dimension")==4&&
          allReal.at("positive_points")==2&&allReal.at("negative_points")==2&&allReal.at("zero_points")==0,
          "A radical grid or the weighted off-diagonal trace pivot was mishandled.");
    const auto nonreal=compute({"z^2+1"},{"z"},{{"sign","z"}});
    check(nonreal.at("distinct_real_points")==0&&nonreal.at("distinct_nonreal_points")==2&&
          nonreal.at("positive_points")==0&&nonreal.at("negative_points")==0,
          "A complex-conjugate pair was treated as real.");
    const auto empty=compute({"x","x-1"},{"x","y"});
    check(empty.at("outcome")=="unit_ideal"&&empty.at("distinct_complex_points")==0&&
          empty.at("unit_certificate").size()==2,"The unit ideal lost its emptiness certificate.");
    check(compute({"x-y"},{"x","y"}).at("outcome")=="positive_dimensional",
          "A positive-dimensional ideal was sent to a finite quotient.");
    const auto large=compute({"x^25","y"},{"x","y"});
    check(large.at("execution")=="partial"&&large.at("outcome")=="finite_quotient_limit"&&
          large.at("has_point_counts")==0,"The finite quotient cap must retain dimension information only.");
    rejects([&]{(void)compute({"x/x-1","y"},{"x","y"});},1);
    rejects([&]{(void)compute({"x^2-1","y"},{"x","y"},{{"sign","x/x"}});},1);
}
void testShapePrimaryDecomposition() {
    const auto compute=[](json entries,json variables) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(variables)}},
            "shape_primary_decomposition").value();
    };
    const auto split=compute({"x-t^2","(t-1)^2*(t+2)*(t^2+1)^3"},{"x","t"});
#ifdef PENTA_HAVE_FLINT
    check(split.at("outcome")=="primary_decomposition_certified"&&split.at("rows")==3&&split.at("columns")==2&&
          split.at("quotient_dimension")==9&&split.at("nilpotent_component_count")==2,
          "Lifted primary decomposition lost its dimensions, components or nonreduced factors.");
    check(split.at("radical_components").at("entries").size()==6&&
          split.at("crt_residue_certificates").at(0).size()==3&&
          split.at("primary_membership_certificates").at(0).size()==2,
          "The lifted shape certificates are incomplete.");
    auto multiplicities=split.at("multiplicities").get<std::vector<int>>();
    std::sort(multiplicities.begin(),multiplicities.end());
    check(multiplicities==std::vector<int>({1,2,3}),"A nilpotence index differs from the independent factorization.");
    ScalarContext verification;
    const auto& params=split.at("parameter_components").at("entries");
    const auto source=[&](std::size_t i){return verification.parse(params.at(i).get<std::string>());};
    auto product=verification.parse("1");
    for(std::size_t row=0;row<3;++row) product=verification.mul(product,source(3*row+1));
    check(verification.zero(verification.expand(verification.sub(product,
          verification.parse("(t-1)^2*(t+2)*(t^2+1)^3"))))=="proved",
          "The lifted primary powers did not reconstruct the original parameter polynomial.");
#else
    check(split.at("execution")=="partial"&&split.at("outcome")=="factorization_unavailable",
          "A build without FLINT should retain shape evidence without claiming factorization.");
#endif
    const auto highDegree=compute({"x-t","t^33+1"},{"x","t"});
    check(highDegree.at("outcome")=="parameter_degree_limit"&&highDegree.at("shape_outcome")=="shape_position"&&
          highDegree.at("quotient_dimension")==33,"A high-degree shape ideal lost its verified scope.");
    const auto nonsplit=compute({"x^2-1","t^2-1"},{"x","t"});
    check(nonsplit.at("outcome")=="zero_dimensional_outside_shape"&&nonsplit.at("has_components")==0,
          "A caller-selected coordinate that does not give shape was accepted.");
    const auto empty=compute({"x","x-1"},{"x","t"});
    check(empty.at("outcome")=="unit_ideal"&&empty.at("unit_certificate").size()==2,"Empty ideal certificate was lost.");
}
void testUnivariatePrimary() {
    const auto compute=[](json entries){
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",{"x"}}},"primary_univariate").value();
    };
    check(compute({"0","0"}).at("outcome")=="zero_ideal","The zero ideal was misclassified.");
    check(compute({"x","x-1"}).at("outcome")=="unit_ideal","Coprime generators did not yield the unit ideal.");
    json result;
    try {
        result=compute({"(x-1)^3*(x^2+1)^2*(x+2)","(x-1)^3*(x^2+1)^2*(x+3)"});
    } catch(const Error& error) {
        if(error.status==4&&std::string(error.what()).find("optional native FLINT")!=std::string::npos)return;
        throw;
    }
    check(result.at("rows")==2&&result.at("columns")==3&&result.at("evidence")=="exact_primary_and_crt_checked",
          "The rational primary and CRT certificate did not materialize.");
    ScalarContext context;
    check(equal(context,result.at("monic_generator"),"(x-1)^3*(x^2+1)^2")&&
          equal(context,result.at("radical_generator"),"(x-1)*(x^2+1)"),
          "The ideal generator or radical differs from the independent exact formula.");
}


void testMultivariatePrincipalPrimary() {
    const auto compute=[](const json& entries,const json& variables=json::array({"x","y"})) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",entries},{"variables",variables}},"principal_primary").value();
    };
    const auto zero=compute({"0"});
    check(zero.at("outcome")=="zero_ideal"&&zero.at("component_count")==1&&zero.at("is_radical")==1&&
          zero.at("multiplicities").empty()&&zero.at("entries")==json::array({"0","0"}),
          "The zero ideal must be one prime component with no finite factor exponent.");
    const auto unit=compute({"-3/7"});
    check(unit.at("outcome")=="unit_ideal"&&unit.at("component_count")==0&&unit.at("is_radical")==1&&
          unit.at("generator_scale")=="-3/7"&&unit.at("radical_generator")=="1",
          "A nonzero constant must give the unit ideal and an empty intersection.");
    rejects([&]{(void)compute({"x","y"});},1);
    rejects([&]{(void)compute({"x/y"});},1);
    rejects([&]{(void)compute({"x+y"},{"x","y","z","w","v"});},1);
    rejects([&]{(void)compute({"x^33+y"});},7);
    json result;
    try {
        result=compute({"(-3/7)*(x+y)^2*(x^2+y^2)^3"});
    } catch(const Error& error) {
        if(error.status==4&&std::string(error.what()).find("optional native FLINT")!=std::string::npos)return;
        throw;
    }
    check(result.at("outcome")=="decomposed"&&result.at("component_count")==2&&result.at("is_radical")==0&&
          result.at("generator_scale")=="-3/7"&&
          result.at("verification")=="exact_primary_intersection_checked",
          "Multivariate primary powers, exact scaling or verification were lost.");
    ScalarContext context;
    check(equal(context,result.at("radical_generator"),"(x+y)*(x^2+y^2)")&&
          equal(context,result.at("monic_generator"),"(x+y)^2*(x^2+y^2)^3"),
          "The radical or normalized principal generator disagrees with the independent exact formula.");
    const auto& values=result.at("entries");
    const auto& powers=result.at("multiplicities");
    bool foundLine=false,foundQuadric=false;
    for(std::size_t i=0;i<powers.size();++i) {
        if(equal(context,values.at(2*i),"x+y")) {
            foundLine=powers.at(i)==2&&equal(context,values.at(2*i+1),"(x+y)^2");
        } else if(equal(context,values.at(2*i),"x^2+y^2")) {
            foundQuadric=powers.at(i)==3&&equal(context,values.at(2*i+1),"(x^2+y^2)^3");
        }
    }
    check(foundLine&&foundQuadric,"The exact prime generators and their powered primary generators disagree.");
    const auto intersecting=compute({"x*y"});
    check(intersecting.at("component_count")==2&&intersecting.at("is_radical")==1&&
          !intersecting.contains("projectors")&&!intersecting.contains("bezout"),
          "Intersecting axes were collapsed or reported as a comaximal decomposition.");
    ScalarContext interrupted(false,[](std::size_t){throw Error(6,"Cancelled principal decomposition.");});
    rejects([&]{(void)executePolynomials(interrupted,{{"entries",{"x*y"}},{"variables",{"x","y"}}},
        "principal_primary");},6);
}

void testDifferentialSquareFreeSeeds() {
    const auto solve=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_decompose").value();
    };
    const json contradiction={{"variables",{"x","y"}},{"entries",{"1","0"}},
        {"constraints",{"x^8","y"}},{"max_closure",1}};
    const auto empty=solve(contradiction);
    check(empty.at("outcome")=="no_admissible_branch"&&empty.at("complete")==1&&
          empty.at("seed_reduction_count")==1&&empty.at("seed_reductions").at(0).at("constraint_index")==1&&
          empty.at("seed_reductions").at(0).at("square_free_seed")=="x"&&
          empty.at("seed_reductions").at(0).at("factor_powers").at(0).at("multiplicity")==8&&
          empty.at("branches").at(0).at("certificate").at("rounds")==1,
          "A repeated monomial seed obscured a contradiction inside the derivative budget.");

    const json preserve={{"variables",{"x","y"}},{"entries",{"0","0"}},
        {"constraints",{"(x^2-1)^4","y^3"}},{"max_closure",0}};
    json split;
    try {
        split=solve(preserve);
    } catch(const Error& error) {
        if(error.status==4&&std::string(error.what()).find("optional native FLINT")!=std::string::npos)return;
        throw;
    }
    check(split.at("outcome")=="decomposed"&&split.at("complete")==1&&split.at("component_count")==2&&
          split.at("seed_reduction_count")==2&&
          split.at("seed_reductions").at(0).at("method")=="verified_square_free_factors"&&
          split.at("seed_reductions").at(0).at("factor_powers").at(0).at("multiplicity")==4,
          "Verified seed reduction dropped an admissible branch or failed to retain its powered factor proof.");
    for(const auto& component:split.at("components")) {
        for(const auto* condition:{"x^2-1","y"}) {
            ScalarContext context;
            const auto membership=executePolynomials(context,{{"variables",preserve.at("variables")},
                {"entries",{condition}},{"rhs",component.at("equations")}},"ideal_reduce");
            check(membership&&membership->at("entries")==json({"0"}),
                  "A reduced seed component failed an original radical condition.");
        }
    }
}

void testDifferentialCharacteristicDecomposition() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_characteristic_decompose").value();
    };
    const auto split=solve({{"variables",{"x","v","a"}},{"entries",{"v^2-4*x"}}});
    check(split.at("complete")==1&&split.at("component_count")==2&&split.at("singular_split_count")==1,
          "Characteristic decomposition did not separate the moving and constant solution components.");
    const auto forced=solve({{"variables",{"x","v","a"}},{"entries",{"v^2-4*x","a-2"}}});
    check(forced.at("complete")==1&&forced.at("component_count")==1&&
          forced.at("components").front().at("leader_order")==1&&
          forced.at("components").front().at("jet_formulas").back()=="2",
          "Exact chart substitution did not retain acceleration two and discard the constant branch.");
    const auto contradictory=solve({{"variables",{"x","v","a"}},{"entries",{"v^2-4*x","a-3"}}});
    check(contradictory.at("complete")==1&&contradictory.at("component_count")==0,
          "A contradicted high-jet equation was accepted in a regular or singular chart.");
    const auto clock=solve({{"variables",{"x","v"}},{"time","t"},{"entries",{"x-t^2","v-2*t"}}});
    check(clock.at("complete")==1&&clock.at("component_count")==1,
          "The regular scalar chart did not differentiate its explicit clock.");
    const auto limited=solve({{"variables",{"x","v","a"}},{"entries",{"v^2-4*x"}},{"max_charts",1}});
    check(limited.at("complete")==0&&limited.at("unresolved_count")!=0,
          "A chart limit incorrectly produced a complete decomposition.");
#endif
}

void testDifferentialRadicalCover() {
    const auto solve=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_decompose").value();
    };
    json request={{"variables",{"u","y","z"}},{"entries",{"0","0","0"}},
        {"constraints",{"u^2-y","y^2-u^2"}},{"map_parameters",{"s"}},
        {"parameter_maps",{{"0","0","s"},{"1","1","s"},{"-1","1","s"}}},{"nonzero",{"z-1"}}};
    const auto cover=solve(request);
    check(cover.at("complete")==1&&cover.at("component_count")==3,
          "A prime map cover of a nonreduced differential ideal did not verify.");
    const auto& proof=cover.at("branches").front().at("ordinary_refinement");
    check(proof.at("method")=="verified_polynomial_parametric_radical_cover"&&
          !proof.at("ordinary_certificate").at("radical_membership").empty(),
          "The exact radical cover did not retain its radical membership evidence.");
    request.at("parameter_maps").erase(2);
    const auto partial=solve(request);
    check(partial.at("complete")==0&&partial.at("unresolved_count")==1,
          "A missing differential prime component was accepted as a complete map cover.");
}

void testTrajectoryRealSignsAndHiddenInput() {
    const auto invoke=[](const json& request,const char* operation) {
        ScalarContext context;
        return executePolynomials(context,request,operation).value();
    };
    json request={{"variables",{"x"}},{"parameters",{"a"}},{"replica",{"xr","ar"}},
        {"entries",{"a^2","x"}},{"witness_search",128}};
    auto report=invoke(request,"trajectory_identifiability");
    check(report.at("ambiguous_parameters")==1&&report.at("witness_trials")>0&&
          report.at("parameter_statuses").front().at("certificate").size()==2,
          "A bounded exact search did not discover an actual ambiguity witness.");
    request.erase("witness_search");
    request["initial_positive"]={"a"};
    report=invoke(request,"trajectory_identifiability");
    check(report.at("identified_parameters")==1&&report.at("parameter_statuses").front().at("evidence")==
          "exact_real_sign_exclusion_after_unequal_parameter_saturation",
          "The exact sign projection did not exclude the reflected parameter pair.");
    request["initial_positive"]={"-a^2"};
    report=invoke(request,"trajectory_identifiability");
    check(report.at("domain_status")=="empty_admissible_domain",
          "An inconsistent positivity condition did not exclude the real initial domain.");

    const json hidden={{"variables",{"x"}},{"entries",{"v","x"}},{"inputs",{"u","w","v"}},
        {"input_derivatives",{"du","dw","dv"}},{"input_residuals",{"du-w","dw-v"}},
        {"input_constraints",{"u"}},{"input_index_depth",2},{"jets",{"y","y1"}},{"jet_columns",2}};
    report=invoke(hidden,"constrained_output_eliminate");
    check(report.at("outcome")=="elimination_ideal_verified"&&report.at("input_prolongation_rounds")==2&&
          report.at("input_invariants")==3&&report.at("input_derivative_graph").at("entries")==json({"0","0","0"}),
          "Repeated exact elimination and tangency did not recover both hidden input constraints.");
}

void testRankTwoPoissonAndRationalReduction() {
    const auto invoke=[](const json& request,const char* operation) {
        ScalarContext context;
        return executePolynomials(context,request,operation).value();
    };
    json field={{"variables",{"x","y","z","w"}},{"entries",{"x*y","0","0","0"}},{"rank_two",1},
        {"hamiltonian_degree",1},{"frame_degree",1}};
    auto report=invoke(field,"poisson_synthesize");
    check(report.at("synthesis_status")=="verified"&&report.at("hamiltonian_status")=="matched",
          "Joint rank-two Hamiltonian discovery failed in four dimensions.");
    field["frame"]={"0","y","0","0"};
    field["hamiltonian"]="y";
    report=invoke(field,"poisson_synthesize");
    ScalarContext context;
    check(report.at("synthesis_status")=="verified"&&equal(context,report.at("entries").at(1),"x*y"),
          "An involutive, noncommuting frame did not recover its rank-two tensor.");
    field["hamiltonian"]="x";
    check(invoke(field,"poisson_synthesize").at("synthesis_status")=="no_match_in_declared_family",
          "A proposed Hamiltonian with a nonzero field derivative was accepted.");
#ifdef PENTA_HAVE_FLINT
    const json quotient={{"variables",{"x","y"}},{"entries",{"x^2","x*y"}}};
    report=invoke(quotient,"discover_rational_integrals");
    check(report.at("factor_count")==2&&report.at("outcome")=="verified_integrals"&&
          equal(context,report.at("entries").front(),"y/x"),
          "Darboux cofactor cancellation did not find the rational invariant y/x.");
#endif
    json graph={{"variables",{"x","y"}},{"entries",{"1","2*x"}},{"chart",{"s"}},
        {"embedding",{"s","s^2"}},{"projection",{"x"}}};
    report=invoke(graph,"restrict_polynomial_flow");
    check(report.at("outcome")=="verified"&&report.at("entries")==json({"1"}),
          "The exact parabola reduction did not recover its scalar field.");
    graph["entries"]={"1","3*x"};
    check(invoke(graph,"restrict_polynomial_flow").at("outcome")=="not_invariant",
          "A polynomial chart with nonzero tangency residual was accepted.");
}

void testRealTrajectoryProjectionAndPoissonBlocks() {
    const auto evaluate=[](const json& request,const char* operation) {
        ScalarContext context;
        return executePolynomials(context,request,operation).value();
    };
#ifdef PENTA_HAVE_FLINT
    const json quartic={{"variables",{"x"}},{"parameters",{"a"}},{"replica",{"xr","ar"}},
        {"entries",{"a^4","x"}},{"initial_positive",{"a"}},{"real_projection",1}};
    const auto proof=evaluate(quartic,"trajectory_identifiability");
    check(proof.at("identified_parameters")==1&&proof.at("parameter_statuses").front().at("evidence")==
          "exact_empty_real_parameter_projection","The real two-parameter projection did not exclude the quartic branch.");
#endif
    const json flow={{"variables",{"x","y","z","w"}},{"entries",{"x*y","0","z*w","0"}},
        {"blocks",{1,1,2,2}},{"hamiltonian_degree",1},{"frame_degree",0}};
    const auto combined=evaluate(flow,"poisson_synthesize");
    check(combined.at("generic_rank")==4&&combined.at("block_count")==2&&
          combined.at("synthesis_status")=="verified"&&combined.at("hamiltonian_status")=="matched"&&
          combined.at("entries").at(2)=="0","The exact direct sum did not give rank-four nonlinear Poisson synthesis.");
}

void testControlledDifferentialDecomposition() {
    const auto solve=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_decompose").value();
    };
    const json survive={{"variables",{"x","y","z"}},{"entries",{"y^2-1","0","0"}},
        {"time","t"},{"constraint","x"},{"control_fields",{{"0","0","1/(z+2)"},{"0","0","t"}}}};
    json split;
    try {
        split=solve(survive);
    } catch(const Error& error) {
        if(error.status==4&&std::string(error.what()).find("optional native FLINT")!=std::string::npos)return;
        throw;
    }
    ScalarContext verifier;
    check(split.at("complete")==1&&split.at("control_count")==2&&split.at("component_count")==2&&
          equal(verifier,split.at("domain_factor"),"z+2")&&
          split.at("evidence")=="exact_joint_localized_differential_prime_decomposition"&&
          equal(verifier,split.at("scaled_dynamics").back(),"z+2")&&
          split.at("scaled_control_fields").at(0).back()=="0"&&
          split.at("scaled_control_fields").at(1).back()=="0",
          "Joint differential closure lost a control pole, produced an input-driven clock or dropped a component.");
    const auto& refinements=split.at("branches").at(0).at("refinements");
    for(const auto& branch:refinements) {
        const auto& closure=branch.at("certificate").at("closure_checks");
        std::set<int> derivations;
        for(const auto& check:closure)derivations.insert(check.at("derivation").get<int>());
        check(closure.size()==6&&derivations==std::set<int>{1,2,3},
              "A retained prime was not replay-checked under every derivation.");
    }

    // The drift forces x=0 after differentiating the constraint y=0.
    // The control preserves y=0 on its own, but moves x out of that branch.
    const json mixed={{"variables",{"x","y"}},{"entries",{"0","x"}},{"constraint","y"},
        {"control_fields",json::array({json::array({"1","0"})})}};
    auto oneField=mixed;
    oneField.erase("control_fields");
    check(solve(oneField).at("component_count")==1,
          "The zero-input differential branch should be nonempty.");
    const auto incompatible=solve(mixed);
    const auto& trace=incompatible.at("branches").at(0).at("certificate").at("prolongations");
    check(incompatible.at("complete")==1&&incompatible.at("outcome")=="no_admissible_branch"&&
          trace.size()==2&&trace.at(0).at("derivation")==1&&trace.at(1).at("derivation")==2,
          "The joint closure stopped before applying the control derivative to the drift constraint.");
    auto insufficient=mixed;
    insufficient["max_closure"]=1;
    const auto partial=solve(insufficient);
    check(partial.at("complete")==0&&partial.at("unresolved_count")==1,
          "A truncated mixed differential closure was reported as complete.");
    // Motion in the last coordinate vanishes on both nonlinear components.
    const json nonlinear={{"variables",{"x","y","z"}},{"entries",{"y^2-2","z^2-2","0"}},
        {"constraint","x"},{"control_fields",{{"0","0","z^2-2"}}}};
    const auto refined=solve(nonlinear);
    const auto& ordinary=refined.at("branches").at(0).at("ordinary_refinement");
    const auto& reconstruction=ordinary.at("ordinary_certificate");
    check(refined.at("complete")==1&&refined.at("component_count")==2&&ordinary.at("method")=="artinian_crt"&&
          reconstruction.at("quotient_dimension")==4&&reconstruction.at("residue_degrees")==json({2,2})&&
          reconstruction.at("projectors").size()==2&&reconstruction.at("annihilator_certificate").is_array(),
          "The nested controlled decomposition dropped its ordinary primary reconstruction certificate.");

    auto bad=mixed;
    bad["control_fields"]=json::array({json::array({"1"})});
    rejects([&]{(void)solve(bad);},1);
}

void testExtendedDifferentialDecomposition() {
    const auto solve=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_decompose").value();
    };
    const json prolonged={{"variables",{"x","y","z"}},{"entries",{"y^2-2","z^2-3","0"}},{"constraint","x"}};
    json finite;
    try {
        finite=solve(prolonged);
    } catch(const Error& error) {
        if(error.status==4&&std::string(error.what()).find("optional native FLINT")!=std::string::npos)return;
        throw;
    }
    check(finite.at("complete")==1&&finite.at("component_count")==1&&
          finite.at("branches").at(0).at("ordinary_refinement").at("complete")==true&&
          finite.at("components").at(0).at("origin").at("kind")=="ordinary_minimal_prime",
          "A finite nonlinear stabilized ideal did not receive a certified minimal-prime refinement.");
    for(const auto* equation:{"x","y^2-2","z^2-3"}) {
        ScalarContext context;
        const auto membership=executePolynomials(context,{{"variables",prolonged.at("variables")},
            {"entries",{equation}},{"rhs",finite.at("components").at(0).at("equations")}},"ideal_reduce");
        check(membership&&membership->at("entries")==json({"0"}),
              "The differential prime does not enforce a forced original nonlinear condition.");
    }
    auto limited=prolonged;
    limited["max_closure"]=1;
    const auto partial=solve(limited);
    check(partial.at("outcome")=="partial_decomposition"&&partial.at("complete")==0&&partial.at("component_count")==0,
          "An unfinished derivative closure was promoted to an ordinary prime decomposition.");

    const json positive={{"variables",{"x","y"}},{"parameters",{"a"}},
        {"entries",{"x^3-a^2","y^5-a^3"}},{"constraints",{"x^3-a^2","y^5-a^3"}}};
    const auto curve=solve(positive);
    check(curve.at("complete")==1&&curve.at("constraint_count")==2&&curve.at("component_count")==1&&
          curve.at("branches").at(0).at("ordinary_refinement").at("method")=="monic_toric_tower_prime",
          "The nonlinear positive-dimensional contraction was not recognized by the ordinary certified kernel.");

    json timed={{"variables",{"x","y"}},{"time","t"},{"entries",{"y","1"}},
                {"constraints",{"x-t^2/2","y-t"}}};
    const auto moving=solve(timed);
    check(moving.at("outcome")=="decomposed"&&moving.at("complete")==1&&
          moving.at("time_symbol")=="t"&&moving.at("component_count")==1,
          "The explicit clock derivative was omitted from a moving nonlinear branch.");
    timed["entries"]={"0","1"};
    const auto impossible=solve(timed);
    check(impossible.at("outcome")=="no_admissible_branch"&&impossible.at("complete")==1,
          "A moving branch inconsistent under D(t)=1 survived prolongation.");
    timed["constraint"]="x";
    rejects([&]{(void)solve(timed);},1);

    const json embedded={{"variables",{"x","y"}},{"parameters",{"a"}},{"entries",{"a/a-1","0"}},
                         {"constraints",{"x*(x+y)","x*y"}}};
    const auto pared=solve(embedded);
    const auto detail=pared.at("branches").at(0).at("ordinary_refinement").at("primary_components");
    check(pared.at("complete")==1&&pared.at("component_count")==1&&pared.at("domain_factor")=="a"&&
          std::any_of(detail.begin(),detail.end(),[](const auto& component){return component.at("minimal")==false;}),
          "An embedded associated prime or canceled parameter exclusion was not handled correctly.");
}

void testDifferentialPrimeDecomposition() {
    const auto decompose=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_decompose").value();
    };
    const json split={{"entries",{"x*y","0"}},{"variables",{"x","y"}},
        {"constraint","(x^2-1)^2*(y-2)"}};
    json components;
    try {
        components=decompose(split);
    } catch(const Error& error) {
        if(error.status==4&&std::string(error.what()).find("optional native FLINT")!=std::string::npos)return;
        throw;
    }
    check(components.at("outcome")=="decomposed"&&components.at("complete")==1&&
          components.at("component_count")==3&&components.at("rows")==5,
          "Automatic factor dimensions or Lie closure of a noninvariant factor differed.");
    std::size_t forced=0,repeated=0;
    for(const auto& branch:components.at("branches")) {
        if(branch.at("multiplicity")==2)++repeated;
        if(branch.at("certificate").at("rounds")==1&&
           !branch.at("certificate").at("prolongations").empty())++forced;
    }
    check(repeated==2&&forced==2,"Differential branch evidence omitted forced or repeated factors.");

    const json affinePrincipal={{"entries",{"y^2-1","0"}},{"variables",{"x","y"}},{"constraint","x"}};
    const auto affine=decompose(affinePrincipal);
    check(affine.at("component_count")==2&&affine.at("complete")==1&&
          affine.at("branches")[0].at("status")=="verified_affine_principal_split"&&affine.at("rows")==4,
          "A stabilized nonradical or reducible affine-principal branch was not split.");
    auto bounded=affinePrincipal;
    bounded["max_closure"]=0;
    const auto partial=decompose(bounded);
    check(partial.at("outcome")=="partial_decomposition"&&partial.at("complete")==0&&
          partial.at("unresolved_count")==1&&partial.at("component_count")==0,
          "A finite budget was incorrectly treated as a closed differential branch.");

    const json nonPrincipal={{"entries",{"y^2","z^2","0"}},{"variables",{"x","y","z"}},{"constraint","x"}};
    const auto resolved=decompose(nonPrincipal);
    check(resolved.at("complete")==1&&resolved.at("component_count")==1&&
          resolved.at("branches")[0].at("status")=="verified_ordinary_primary_refinement",
          "The stabilized non-principal monomial closure was not refined to its checked prime.");

    const json redundant={{"entries",{"0","x*y"}},{"variables",{"x","y"}},{"constraint","x*(y-1)"}};
    check(decompose(redundant).at("component_count")==1,"A contained differential component was retained.");

    json pole={{"entries",{"(x-1)*(x+1)/(x+1)"}},{"variables",{"x"}},{"constraint","x^2-1"}};
    const auto admitted=decompose(pole);
    ScalarContext verifier;
    check(admitted.at("component_count")==1&&admitted.at("discarded_count")==1&&
          equal(verifier,admitted.at("domain_factor"),"x+1"),
          "A canceled source pole was treated as an admissible prime branch.");
    pole["nonzero"]={"x-1"};
    check(decompose(pole).at("outcome")=="no_admissible_branch","Explicit inequation did not exclude the last branch.");
    pole["nonzero"]={"x-x"};
    check(decompose(pole).at("evidence")=="identically_zero_explicit_inequation",
          "An exact contradictory inequation did not give its own empty domain proof.");

    const auto parameters=decompose({{"entries",{"a"}},{"variables",{"x"}},
        {"parameters",{"a"}},{"constraint","x"}});
    check(parameters.at("complete")==1&&parameters.at("component_count")==1&&parameters.at("rows")==2,
          "A constant parameter forced by a differentiated constraint was not retained.");
    const auto ambient=decompose({{"entries",{"1/x"}},{"variables",{"x"}},{"constraint","0"}});
    check(ambient.at("component_count")==1&&ambient.at("entries")[1]=="0"&&
          equal(verifier,ambient.at("domain_factor"),"x"),
          "The zero differential ideal lost its ambient localization.");

    ScalarContext interrupt(false,[](std::size_t){throw Error(6,"cancelled");});
    rejects([&]{(void)executePolynomials(interrupt,split,"differential_decompose");},6);
}

void testExactDaeDecomposition() {
    const auto analyze=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"dae_decompose").value();
    };
    const json conflict={{"entries",{"u-1","u-2"}},{"variables",{"x","z"}},
                         {"velocities",{"u","v"}}};
    const auto contradictory=analyze(conflict);
    check(contradictory.at("complete")==1&&contradictory.at("outcome")=="no_admissible_branch"&&
          contradictory.at("singular_status")=="excluded",
          "An inconsistent rank-deficient DAE must have a verified empty singular branch.");

#ifdef PENTA_HAVE_FLINT
    json semiExplicit={{"entries",{"u-x","z^2-1"}},{"variables",{"x","z"}},
                       {"velocities",{"u","v"}}};
    const auto pieces=analyze(semiExplicit);
    ScalarContext verifier;
    check(pieces.at("complete")==1&&pieces.at("component_count")==2&&
          pieces.at("regular_complete")==1&&pieces.at("differentiated_residuals")==json({2})&&
          equal(verifier,pieces.at("velocity_jacobian_determinant"),"2*z")&&
          equal(verifier,pieces.at("acceleration_numerators").at(0),"2*z*u"),
          "The exact semi-explicit DAE did not split both regular branches and verify its acceleration.");
    semiExplicit["nonzero"]={"z+1"};
    check(analyze(semiExplicit).at("component_count")==1,
          "The explicit nonzero domain did not remove the checked branch.");

    const auto clock=analyze({{"entries",{"u^2-t"}},{"variables",{"x"}},{"velocities",{"u"}},{"time","t"}});
    check(clock.at("complete")==1&&clock.at("component_count")==1&&clock.at("singular_status")=="excluded"&&
          clock.at("singular_acceleration_checked")==1&&
          equal(verifier,clock.at("acceleration_numerators").at(0),"1"),
          "The clock-dependent nonlinear velocity residual must exclude its nonsmooth singular jet.");

    const auto three=analyze({{"entries",{"u^2-t","v-y","w-z"}},{"variables",{"x","y","z"}},
        {"velocities",{"u","v","w"}},{"time","t"}});
    check(three.at("singular_status")=="excluded"&&three.at("singular_acceleration_checked")==0&&
          three.at("singular_certificate").at("test")=="necessary_cramer_minors",
          "A singular Cramer inconsistency was not verified when acceleration symbols exceed ring limits.");

    const auto powered=analyze({{"entries",{"(u^2-t)^3"}},{"variables",{"x"}},{"velocities",{"u"}},{"time","t"}});
    check(powered.at("complete")==1&&powered.at("residual_normalizations").size()==1&&
          equal(verifier,powered.at("velocity_jacobian_determinant"),"2*u"),
          "Removing repeated exact residual factors must preserve the underlying DAE and recover its regular chart.");

    const auto crossing=analyze({{"entries",{"u^2-x"}},{"variables",{"x"}},{"velocities",{"u"}}});
    check(crossing.at("complete")==1&&crossing.at("component_count")==2&&
          crossing.at("singular_status")=="resolved_by_stratification"&&
          crossing.at("singular_certificate").at("realization_cover").at("branches").at(0)
                  .at("transverse_at_every_candidate_jet")==true&&
          equal(verifier,crossing.at("singular_certificate").at("realization_cover").at("branches").at(0)
                         .at("extended_accelerations").at(0),"1/2"),
          "A regular branch with polynomial acceleration did not certify its transverse rank loss.");

    json mixed={{"entries",{"x*(u-1)"}},{"variables",{"x"}},{"velocities",{"u"}}};
    const auto strata=analyze(mixed);
    check(strata.at("complete")==1&&strata.at("regular_component_count")==1&&
          strata.at("singular_component_count")==2&&strata.at("component_count")==3,
          "The regular branch and both singular jets must be covered.");
    bool stationary=false,transverse=false;
    for(const auto& branch:strata.at("singular_certificate").at("realization_cover").at("branches")) {
        if(branch.at("proof")=="persistent_polynomial_jet_graph")stationary=true;
        if(branch.at("proof")=="polynomial_regular_branch_extension"&&
           branch.at("transverse_at_every_candidate_jet")==true)transverse=true;
    }
    check(stationary&&transverse,"The crossing jet and persistent jet need distinct realization evidence.");
    mixed["nonzero"]={"u"};
    const auto restricted=analyze(mixed);
    check(restricted.at("complete")==1&&restricted.at("singular_component_count")==1,
          "The singular classification failed to preserve the separately declared domain guard.");

    const auto singular=analyze({{"entries",{"u^2-t^2*(t+1)"}},{"variables",{"x"}},
                                 {"velocities",{"u"}},{"time","t"}});
    check(singular.at("complete")==0&&singular.at("component_count")==1&&singular.at("regular_complete")==1&&
          singular.at("singular_status")=="unresolved"&&
          !singular.at("singular_certificate").at("necessary_projected_equations").empty(),
          "Failure of a persistent graph must not discard a genuine crossing outside polynomial continuation.");
#endif

    rejects([&]{(void)analyze({{"entries",{"(u-1)*x/x"}},{"variables",{"x"}},{"velocities",{"u"}}});},1);
    rejects([&]{(void)analyze({{"entries",{"u-x"}},{"variables",{"x"}},{"velocities",{"x"}}});},1);
    ScalarContext cancelled(false,[](std::size_t){throw Error(6,"cancelled");});
    rejects([&]{(void)executePolynomials(cancelled,conflict,"dae_decompose");},6);
}

void testProlongedDaeJetGraphs() {
    const auto analyze=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"dae_decompose").value();
    };
    const auto has=[](const json& report,const char* expected) {
        ScalarContext proof;
        const auto& values=report.at("entries");
        for(std::size_t i=1;i<values.size();i+=2)
            if(equal(proof,values.at(i),expected))return true;
        return false;
    };
    const auto chain=analyze({{"entries",{"u-y","v-z-t^2","x-t^4"}},
        {"variables",{"x","y","z"}},{"velocities",{"u","v","w"}},{"time","t"}});
    check(chain.at("complete")==1&&chain.at("jet_graph_verified")==1&&chain.at("prolongation_rounds")==3&&
          chain.at("free_velocity_count")==0&&has(chain,"x-t^4")&&has(chain,"y-4*t^3")&&
          has(chain,"z-11*t^2")&&has(chain,"w-22*t"),
          "The index-three clock-driven chain must close after three exact tangencies.");
    check(chain.at("jet_closure_certificate").at("rounds").size()==4&&
          chain.at("jet_closure_certificate").at("realization")=="polynomial_graph_with_free_smooth_velocity_controls",
          "The prolonged DAE report must carry the full verified elimination chain and the realization proof.");

    const auto nonlinear=analyze({{"entries",{"u-y-x^2","x-t^2"}},
        {"variables",{"x","y"}},{"velocities",{"u","v"}},{"time","t"}});
    check(nonlinear.at("complete")==1&&nonlinear.at("singular_status")=="resolved_by_jet_closure"&&
          has(nonlinear,"y-2*t+t^4")&&has(nonlinear,"v-2+4*t^3"),
          "A nonlinear globally singular DAE must recover the hidden state and its tangent velocity.");

    const auto repeated=analyze({{"entries",{"u-z^2","x"}},
        {"variables",{"x","z"}},{"velocities",{"u","v"}}});
    check(repeated.at("complete")==1&&has(repeated,"z")&&has(repeated,"v"),
          "A repeated hidden constraint must be replaced by its checked square-free consequence before tangency.");

    const auto controlledRequest=json{{"entries",{"u-z^2"}},{"variables",{"x","z"}},{"velocities",{"u","v"}}};
    const auto controlled=analyze(controlledRequest);
    check(controlled.at("complete")==1&&controlled.at("free_velocity_count")==1&&has(controlled,"u-z^2")&&
          controlled.at("jet_closure_certificate").at("free_velocity_symbols")==json({"v"}),
          "An underdetermined smooth polynomial graph must keep its free velocity control.");
    auto guarded=controlledRequest;
    guarded["nonzero"]={"u-z^2"};
    const auto excluded=analyze(guarded);
    check(excluded.at("complete")==1&&excluded.at("component_count")==0&&
          excluded.at("jet_closure_certificate").at("status")=="empty_declared_domain",
          "A declared inequation identically zero on the graph must exclude every jet.");
    guarded["nonzero"]={"z"};
    check(analyze(guarded).at("jet_graph_verified")==1,
          "A valid inequation must leave the open portion of the jet graph admissible.");

    const auto forced=analyze({{"entries",{"u-z","x-a*t^2","z-2*t"}},
        {"variables",{"x","z"}},{"velocities",{"u","v"}},{"time","t"},{"parameters",{"a"}}});
    check(forced.at("complete")==1&&has(forced,"a-1")&&has(forced,"x-t^2")&&has(forced,"v-2"),
          "Consistency on an open clock interval must infer the exact parameter relation.");
    const auto incompatible=analyze({{"entries",{"u","x","t*(t-1)"}},
        {"variables",{"x"}},{"velocities",{"u"}},{"time","t"}});
    check(incompatible.at("complete")==1&&incompatible.at("component_count")==0&&
          incompatible.at("jet_closure_certificate").at("status")=="inconsistent_prolongation",
          "Isolated clock values cannot support a local advancing-time trajectory.");

    const auto positive=analyze({{"entries",{"u-1","(1+t^2)*z-x","0"}},
        {"variables",{"x","z"}},{"velocities",{"u","w"}},{"time","t"}});
    check(positive.at("complete")==1&&positive.at("jet_graph_kind")=="rational"&&
          has(positive,"(1+t^2)*w+2*t*z-1"),
          "The hidden velocity of a constrained rational chart must be fully realized.");
    const auto& formulas=positive.at("jet_closure_certificate").at("rational_pivot_formulas");
    check(std::any_of(formulas.begin(),formulas.end(),[](const auto& formula) {
        return formula.at("pivot")=="w"&&formula.at("nonzero_proof").at("method")=="strict_sign_even_powers";
    }),"A globally nonzero denominator must carry a checked sign bound.");

    const auto highIndex=analyze({{"entries",{"u-z","(1+t^2)*x-t"}},
        {"variables",{"x","z"}},{"velocities",{"u","w"}},{"time","t"}});
    check(highIndex.at("complete")==1&&highIndex.at("jet_graph_kind")=="rational"&&
          highIndex.at("prolongation_rounds")>=2,
          "A square globally singular DAE must recover the rational high-index jet.");

    auto guardedChart=json{{"entries",{"u-1","t*z-x","0"}},
        {"variables",{"x","z"}},{"velocities",{"u","w"}},{"time","t"}};
    const auto chartWithoutGuard=analyze(guardedChart);
    check(chartWithoutGuard.at("complete")==0&&chartWithoutGuard.at("jet_graph_kind")=="unavailable",
          "A vanishing pivot denominator must leave the uncovered chart unresolved.");
    guardedChart["nonzero"]={"t"};
    const auto chart=analyze(guardedChart);
    check(chart.at("complete")==1&&chart.at("jet_graph_kind")=="rational"&&has(chart,"t*w+z-1"),
          "A declared nonzero clock must certify the rational jet chart.");
    check(chart.at("jet_closure_certificate").at("rounds").front().contains("domain_localization"),
          "Each guarded jet round must record the exact localization evidence.");

    const auto impliedGuard=analyze({{"entries",{"t*w-1","x","0"}},
        {"variables",{"x","z"}},{"velocities",{"u","w"}},{"time","t"}});
    check(impliedGuard.at("complete")==1&&impliedGuard.at("jet_graph_kind")=="rational",
          "The equations themselves can imply a nowhere-zero pivot on the admissible locus.");
    const auto& impliedFormulas=impliedGuard.at("jet_closure_certificate").at("rational_pivot_formulas");
    check(std::any_of(impliedFormulas.begin(),impliedFormulas.end(),[](const auto& formula) {
        return formula.at("pivot")=="w"&&formula.at("nonzero_proof").at("method")=="localized_unit_identity";
    }),"An implied nonzero denominator must carry a unit-ideal witness.");

    const auto excludedSupport=analyze({{"entries",{"t*x","u-1","0"}},
        {"variables",{"x"}},{"velocities",{"u"}},{"time","t"},{"nonzero",{"t"}}});
    check(excludedSupport.at("complete")==1&&excludedSupport.at("component_count")==0&&
          excludedSupport.at("jet_closure_certificate").at("rounds").front().contains("domain_localization"),
          "Guard localization must expose x=0 and then exclude its incompatible prescribed derivative.");

    const auto coupledRequest=json{{"entries",{"x*u+y*v-1","y*u-x*v","0"}},
        {"variables",{"x","y"}},{"velocities",{"u","v"}},{"nonzero",{"x^2+y^2"}}};
    const auto coupled=analyze(coupledRequest);
    const auto& coupledProof=coupled.at("jet_closure_certificate");
    check(coupled.at("complete")==1&&coupled.at("jet_graph_kind")=="rational"&&
          coupled.at("free_velocity_count")==0&&coupledProof.at("realization")=="coupled_rational_velocity_block",
          "A square velocity block with repeated leading coordinates must have a complete guarded realization.");
    const auto checkCramer=[](const json& block,const std::vector<std::string>& expected) {
        ScalarContext context;
        const auto det=context.parse(block.at("determinant").get<std::string>());
        const auto radial=context.parse("x^2+y^2");
        const auto& numerators=block.at("velocity_numerators");
        check(numerators.size()==expected.size(),"The coupled velocity certificate has the wrong dimension.");
        for(std::size_t i=0;i<expected.size();++i) {
            const auto num=context.parse(numerators.at(i).get<std::string>());
            check(context.zero(context.sub(context.mul(radial,num),context.mul(det,context.parse(expected[i]))))=="proved",
                  "A verified velocity formula does not equal its independent closed form.");
        }
    };
    checkCramer(coupledProof.at("coupled_velocity_block"),{"x","y"});

    const auto constrained=analyze({{"entries",{"z-x^2","x*u+y*v-1","y*u-x*v","0"}},
        {"variables",{"z","x","y"}},{"velocities",{"w","u","v"}},{"nonzero",{"x^2+y^2"}}});
    const auto& constrainedProof=constrained.at("jet_closure_certificate");
    check(constrained.at("complete")==1&&constrained.at("prolongation_rounds")>=1&&
          constrainedProof.at("realization")=="coupled_rational_velocity_block",
          "A differentiated state constraint must be preserved by the coupled velocity solution.");
    checkCramer(constrainedProof.at("coupled_velocity_block"),{"2*x^2","x","y"});

    auto unresolvedBlock=coupledRequest;
    unresolvedBlock["entries"]={"x*u+y*v","y*u-x*v","0"};
    unresolvedBlock.erase("nonzero");
    check(analyze(unresolvedBlock).at("complete")==0,
          "A rank-deficient point cannot be discarded without a nonvanishing proof.");

    auto controlledBlockRequest=json{{"entries",{"x*u+y*v-z*w-1","y*u-x*v"}},
        {"variables",{"x","y","z"}},{"velocities",{"u","v","w"}},{"nonzero",{"x^2+y^2"}}};
    const auto controlledBlock=analyze(controlledBlockRequest);
    const auto& controlProof=controlledBlock.at("jet_closure_certificate");
    check(controlledBlock.at("complete")==1&&controlledBlock.at("free_velocity_count")==1&&
          controlProof.at("realization")=="coupled_rational_velocity_block"&&
          controlProof.at("free_velocity_symbols")==json({"w"}),
          "A rank-two coupled block must keep its third velocity as a smooth control.");
    const auto& controlCramer=controlProof.at("coupled_velocity_block");
    check(controlCramer.at("pivot_velocity_symbols")==json({"u","v"})&&
          controlCramer.at("free_velocity_symbols")==json({"w"}),
          "The coupled chart must expose the exact pivot and free velocity coordinates.");
    checkCramer(controlCramer,{"x*(1+z*w)","y*(1+z*w)"});

    const auto stateControl=analyze({{"entries",{"z-x^2","y*u-x*v-1"}},
        {"variables",{"z","x","y"}},{"velocities",{"w","u","v"}},{"nonzero",{"x"}}});
    const auto& stateControlProof=stateControl.at("jet_closure_certificate");
    check(stateControl.at("complete")==1&&stateControl.at("prolongation_rounds")>=1&&
          stateControl.at("free_velocity_count")==1&&
          stateControlProof.at("free_velocity_symbols")==json({"u"}),
          "Tangency to z=x squared must keep u free when only the nonleading pivot x is guarded.");
    const auto& stateBlock=stateControlProof.at("coupled_velocity_block");
    check(stateBlock.at("pivot_velocity_symbols")==json({"w","v"}),
          "The coupled solver must find the allowed nonleading v pivot.");
    ScalarContext independent;
    const auto pivotFactor=independent.parse(stateBlock.at("determinant").get<std::string>());
    const auto first=independent.parse(stateBlock.at("velocity_numerators").at(0).get<std::string>());
    const auto second=independent.parse(stateBlock.at("velocity_numerators").at(1).get<std::string>());
    check(independent.zero(independent.sub(first,independent.mul(pivotFactor,independent.parse("2*x*u"))))=="proved"&&
          independent.zero(independent.sub(independent.mul(independent.parse("x"),second),
                         independent.mul(pivotFactor,independent.parse("y*u-1"))))=="proved",
          "The free-control chart must reproduce w=2*x*u and v=(y*u-1)/x.");

    controlledBlockRequest["entries"]={"x*u+y*v-z*w-1","y*u-x*v","w^2-1","0"};
    check(analyze(controlledBlockRequest).at("complete")==0,
          "A nonlinear free-velocity restriction cannot be discarded by an affine minor.");

    const auto nongraph=analyze({{"entries",{"u^2-x","u^2-x"}},
        {"variables",{"x"}},{"velocities",{"u"}}});
    check(nongraph.at("complete")==0&&nongraph.at("jet_graph_verified")==0,
          "A nonlinear algebraic velocity correspondence must retain an unresolved result without a graph proof.");
}

void testMeasuredDifferentialJetFiber() {
    const auto analyze=[](json request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_jet_fiber").value();
    };
    json request={{"entries",{"a*x","x^2"}},{"variables",{"x"}},{"parameters",{"a"}},
        {"observed_rows",1},{"observed_columns",2},{"measured",{"1","1"}}};
    const auto ambiguous=analyze(request);
    check(ambiguous.at("outcome")=="multiple_real_finite_jet"&&ambiguous.at("distinct_real_points")==2&&
          ambiguous.at("distinct_complex_points")==2&&ambiguous.at("jet_formulas").at("columns")==2,
          "The sign ambiguity of a measured squared observation was lost.");
    ScalarContext c;
    const auto basis=ambiguous.at("entries").get<std::vector<std::string>>();
    check(run(c,"ideal_reduce",{"a-1/2"},{"x","a"},{{"rhs",basis}}).at("member")==true,
          "The independent parameter value was not validated by the measured jet fiber.");
    request["measured"]={"-1","0"};
    const auto nonreal=analyze(request);
    check(nonreal.at("outcome")=="no_real_compatible_point"&&nonreal.at("distinct_complex_points")==2,
          "A nonreal compatibility fiber was mistaken for an attainable initial condition.");

    json pole={{"entries",{"1/x","x"}},{"variables",{"x"}},
        {"observed_rows",1},{"observed_columns",1},{"measured",{"0"}}};
    const auto excluded=analyze(pole);
    check(excluded.at("outcome")=="no_real_compatible_point"&&excluded.at("distinct_complex_points")==0&&
          excluded.at("localization_guard")=="x","An exact source pole survived localization.");
    pole["observed_columns"]=2;
    pole["measured"]={"1e-30","1e30"};
    const auto nearPole=analyze(pole);
    check(nearPole.at("outcome")=="unique_real_finite_jet"&&nearPole.at("distinct_real_points")==1&&
          nearPole.at("entries").size()==1&&equal(c,nearPole.at("entries").at(0),"x-1e-30"),
          "The near-pole rational point was rounded, rejected or returned with its inverse variable.");
    pole["entries"]={"x/x","x"};
    pole["observed_columns"]=1;
    pole["measured"]={"0"};
    check(analyze(pole).at("distinct_real_points")==0,"Cancellation of the source pole changed the measured fiber.");

    const auto flat=analyze({{"entries",{"0","1"}},{"variables",{"x"}},
        {"observed_rows",1},{"observed_columns",1},{"measured",{"1"}}});
    check(flat.at("outcome")=="positive_dimensional_complex_fiber"&&flat.at("has_point_counts")==0,
          "Positive algebraic dimension improperly asserted real compatibility.");
    rejects([&]{(void)analyze({{"entries",{"0","x"}},{"variables",{"x"}},
        {"observed_rows",1},{"observed_columns",1},{"measured",{"x/x"}}});},1);
}
void testTrajectoryIdentifiability() {
    const auto analyze=[](json request, const char* action="trajectory_identifiability") {
        ScalarContext context;
        return executePolynomials(context,request,action).value();
    };
    json driven={{"entries",{"a+b*u","x"}},{"variables",{"x"}},{"parameters",{"a","b"}},
        {"replica",{"xr","ar","br"}},{"inputs",{"u"}},{"input_law",{"u"}},{"input_initial",{"1"}}};
    const auto varying=analyze(driven);
    check(varying.at("closure")==true&&varying.at("identified_parameters")==2&&
          varying.at("ambiguous_parameters")==0&&varying.at("input_convention")=="fixed_common_input_initial_values",
          "Known exponential excitation did not give global identification.");
    driven["input_initial"]={"0"};
    driven["witness"]={"0","2","1","0","0","2","3","0"};
    const auto quiet=analyze(driven);
    check(quiet.at("identified_parameters")==1&&quiet.at("ambiguous_parameters")==1&&
          quiet.at("witness_status")=="verified_trajectory_pair",
          "An unexcited input must admit an exact ambiguity counterexample for b.");
    driven.erase("input_initial");
    const auto common=analyze(driven);
    check(common.at("input_convention")=="all_admissible_common_input_initial_values"&&
          common.at("ambiguous_parameters")==1,"Identifiability incorrectly assumed generic input excitation.");
    driven["input_constraints"]={"u"};
    check(analyze(driven).at("input_invariants")==1,"An exact invariant input branch was rejected.");
    driven["input_constraints"]={"u-1"};
    rejects([&]{(void)analyze(driven);},1);
    driven.erase("input_constraints");
    driven["input_law"]={"a*u"};
    rejects([&]{(void)analyze(driven);},1);
    driven["input_law"]={"a/a*u"};
    rejects([&]{(void)analyze(driven);},1);
    driven["input_law"]={"u"};
    driven["witness"]={"0","2","1","0","0","2","3","1"};
    check(analyze(driven).at("witness_status")=="different_known_initial_values",
          "Different known input initials must not certify ambiguity for one experiment.");
    driven["input_initial"]={"1"};
    driven["max_order"]=1;
    const auto finite=analyze(driven);
    check(finite.at("closure")==false&&finite.at("ambiguous_parameters")==0&&finite.at("identified_parameters")==0,
          "Finite insufficient jets incorrectly established global conclusions.");

    json even={{"entries",{"a^2","x"}},{"variables",{"x"}},{"parameters",{"a"}},
        {"replica",{"xr","ar"}},{"witness",{"0","2","0","-2"}}};
    check(analyze(even).at("ambiguous_parameters")==1,
          "The globally ambiguous sign in a squared parameter was missed.");
    even["initial_equalities"]={"a-2"};
    const auto fixed=analyze(even);
    check(fixed.at("identified_parameters")==1&&fixed.at("witness_status")=="equations_failed",
          "The initial restriction was not enforced in both copies.");
    even["initial_equalities"]={"a-2","a+2"};
    check(analyze(even).at("domain_status")=="empty_admissible_domain",
          "An empty initial domain must be identified separately from uniqueness.");
    even.erase("initial_equalities");
    even["entries"]={"1/a","x"};
    even["witness"]={"0","0","0","0"};
    const auto rational=analyze(even);
    check(rational.at("identified_parameters")==1&&rational.at("witness_status")=="excluded_point",
          "The rational analysis lost its source denominator exclusion.");
    even["entries"]={"a^3","x"};
    even["witness"]={"0","1","0","-1"};
    const auto cubic=analyze(even);
    check(cubic.at("ambiguous_parameters")==0&&cubic.at("identified_parameters")==1&&
          cubic.at("parameter_statuses").at(0).at("evidence")=="real_quadratic_factor_excludes_distinct_values",
          "A real-injective cubic should certify identification despite its complex-valued coincidences.");

    const json inputOutput={{"entries",{"u*x","x^2"}},{"variables",{"x"}},{"inputs",{"u"}},
        {"input_law",{"u"}},{"jets",{"y","y1","y2"}},{"jet_columns",3}};
    const auto projected=analyze(inputOutput,"constrained_output_eliminate");
    ScalarContext proof;
    const auto reduction=executePolynomials(proof,{{"entries",{"y2-2*u*y-4*u^2*y"}},
        {"variables",{"u","y","y1","y2"}},{"rhs",projected.at("entries")}},"ideal_reduce");
    check(projected.at("outcome")=="elimination_ideal_verified"&&projected.at("derivative_order")==2&&
          reduction&&equal(proof,reduction->at("entries").at(0),"0"),
          "State elimination did not substitute the actual known input derivative.");
}

void testImplicitInputLaw() {
    const auto analyze=[](const json& request, const char* action="trajectory_identifiability") {
        ScalarContext context;
        return executePolynomials(context,request,action).value();
    };
    auto implicit=json{{"entries",{"a+b*u","x"}},{"variables",{"x"}},{"parameters",{"a","b"}},
        {"replica",{"xr","ar","br"}},{"inputs",{"u"}},{"input_derivatives",{"du"}},
        {"input_residuals",{"(u+1)*(du-u)"}},{"input_initial",{"1"}}};
    const auto varying=analyze(implicit);
    ScalarContext proof;
    check(varying.at("identified_parameters")==2&&
          varying.at("input_law_status")=="implicit_full_column_rank_certified"&&
          equal(proof,varying.at("input_regularity_guard"),"u+1")&&
          equal(proof,varying.at("input_derivative_graph").at("entries").at(0),"u"),
          "The exact implicit derivative graph or its determinant guard was lost.");
    implicit["input_initial"]={"-1"};
    check(analyze(implicit).at("domain_status")=="empty_admissible_domain",
          "An input with a singular initial Jacobian was accepted.");
    implicit["input_initial"]={"1"};
    implicit["input_residuals"]={"du^2-u^2"};
    implicit["input_branch"]={"-u"};
    const auto nonlinear=analyze(implicit);
    check(nonlinear.at("identified_parameters")==2&&
          nonlinear.at("input_law_status")=="implicit_rational_branch_certified"&&
          equal(proof,nonlinear.at("input_derivative_graph").at("entries").at(0),"-u"),
          "A regular nonlinear input branch did not reduce to the checked rational law.");
    implicit["input_branch"]={"u+1"};
    rejects([&]{(void)analyze(implicit);},1);
    implicit.erase("input_branch");
    implicit["input_residuals"]={"du-u","du^2-u^2"};
    check(analyze(implicit).at("input_law_equations")==2,
          "A redundant nonlinear equation was rejected despite an affine determining subsystem.");
    implicit["input_residuals"]={"du-u","du-u-1"};
    rejects([&]{(void)analyze(implicit);},1);
    implicit["input_residuals"]={"du-u"};
    implicit["input_residual_conditions"]={{{"relation","nonzero"},{"expression","du"}}};
    implicit["input_initial"]={"0"};
    check(analyze(implicit).at("domain_status")=="empty_admissible_domain",
          "A cancelled source guard involving an input derivative was discarded.");
    implicit["input_residual_conditions"]={{{"relation","nonzero"},{"expression","a"}}};
    rejects([&]{(void)analyze(implicit);},1);
    implicit.erase("input_residual_conditions");
    implicit["input_law"]={"u"};
    rejects([&]{(void)analyze(implicit);},1);

    const json constrained={{"entries",{"w","x"}},{"variables",{"x"}},{"inputs",{"u","w"}},
        {"input_derivatives",{"du","dw"}},{"input_residuals",{"du-u"}},
        {"input_constraints",{"w-u^2"}},{"jets",{"y","y1","y2"}},{"jet_columns",3}};
    const auto eliminated=analyze(constrained,"constrained_output_eliminate");
    check(eliminated.at("outcome")=="elimination_ideal_verified"&&eliminated.at("input_law_equations")==2&&
          equal(proof,eliminated.at("input_derivative_graph").at("entries").at(1),"2*u^2"),
          "Differentiated input constraints did not complete the implicit rate graph.");
    ScalarContext reductionContext;
    const auto checked=executePolynomials(reductionContext,{{"entries",{"y2-2*u^2"}},
        {"variables",{"u","w","y","y1","y2"}},{"rhs",eliminated.at("entries")}},"ideal_reduce");
    check(checked&&equal(reductionContext,checked->at("entries").at(0),"0"),
          "Output-jet elimination ignored the implicit differentiated input constraint.");

    const auto algebraic=analyze({{"entries",{"u","x"}},{"variables",{"x"}},{"time","t"},
        {"inputs",{"u"}},{"input_derivatives",{"du"}},{"input_constraints",{"u-t^2"}},
        {"jets",{"y","y1","y2"}},{"jet_columns",3}},"constrained_output_eliminate");
    check(algebraic.at("outcome")=="elimination_ideal_verified"&&
          equal(proof,algebraic.at("input_derivative_graph").at("entries").at(0),"2*t"),
          "An algebraic input constraint with a known clock did not synthesize its rate.");

    const auto lifted=analyze({{"entries",{"u","x"}},{"variables",{"x"}},{"inputs",{"u","v"}},
        {"input_derivatives",{"du","dv"}},{"input_residuals",{"du-v"}},
        {"input_constraints",{"v^2-u"}},{"jets",{"y","y1","y2"}},{"jet_columns",3}},
        "constrained_output_eliminate");
    check(lifted.at("outcome")=="elimination_ideal_verified"&&
          equal(proof,lifted.at("input_regularity_guard"),"2*v")&&
          equal(proof,lifted.at("input_derivative_graph").at("entries").at(0),"v")&&
          equal(proof,lifted.at("input_derivative_graph").at("entries").at(1),"1/2"),
          "The first-order lift of the algebraic input rate did not retain both regular branches.");
}

void testDifferentialIdentifiability() {
    const auto analyze=[](json request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_identifiability").value();
    };
    const json initial={{"entries",{"a+b","x"}},{"variables",{"x"}},
        {"parameters",{"a","b"}},{"combinations",{"a+b","a","x"}}};
    const auto sum=analyze(initial);
    const std::vector<std::size_t> rankHistory{1,2,2};
    check(sum.at("closure_reason")=="lie_closed"&&sum.at("generic_rank")==2&&sum.at("state_rank")==1&&
          sum.at("parameter_rank")==1&&sum.at("derivative_order")==2&&sum.at("rank_by_order")==rankHistory,
          "The additive parameter model did not acquire its exact all-order rank.");
    check(sum.at("identified_parameters")==0&&sum.at("identified_combinations")==2&&
          sum.at("ambiguous_combinations")==1&&sum.at("combination_statuses").at(0).at("status")=="locally_identifiable"&&
          sum.at("combination_statuses").at(1).at("status")=="locally_ambiguous"&&
          sum.at("combination_statuses").at(1).at("directional_witness")!="0",
          "The additive parameter fibre did not distinguish the identifiable combination and ambiguous coordinates.");
    check(sum.at("span_coefficients").at("columns")==3&&sum.at("ambiguity_directions").at("rows")==3&&
          sum.at("ambiguity_directions").at("columns")==1,
          "The exact reconstruction and ambiguity certificates have the wrong dimensions.");
    auto limited=initial;
    limited["max_order"]=0;
    const auto finite=analyze(limited);
    check(finite.at("closure")==false&&finite.at("outcome")=="finite_jet_analysis_certified"&&
          finite.at("parameter_statuses").at(0).at("status")=="unresolved_beyond_order"&&
          finite.at("identified_combinations")==1,
          "An incomplete finite jet run asserted all-order ambiguity or hid available local evidence.");
    const auto signAmbiguity=analyze({{"entries",{"0","x^2"}},{"variables",{"x"}},{"combinations",{"x"}}});
    check(signAmbiguity.at("closure_reason")=="full_rank"&&signAmbiguity.at("identified_combinations")==1&&
          !signAmbiguity.at("regularity_conditions").empty()&&signAmbiguity.at("domain_conditions").empty(),
          "The squared observation should certify local recovery away from a singular guard, with no original domain restriction.");
    const auto constant=analyze({{"entries",{"-x","2"}},{"variables",{"x"}},{"combinations",{"x"}}});
    check(constant.at("generic_rank")==0&&constant.at("closure_reason")=="lie_closed"&&
          constant.at("ambiguous_combinations")==1,"The constant-output model should have rank zero with certified ambiguity.");
    const auto cancelledPole=analyze({{"entries",{"x/x","x"}},{"variables",{"x"}}});
    check(cancelledPole.at("generic_rank")==1&&!cancelledPole.at("domain_conditions").empty(),
          "The cancelled source pole was lost during identifiability analysis.");
#ifdef PENTA_HAVE_FLINT
    const auto product=analyze({{"entries",{"a*b*x","x"}},{"variables",{"x"}},
        {"parameters",{"a","b"}},{"combinations",{"a*b","a","x"}}});
    check(product.at("parameter_rank")==1&&product.at("identified_combinations")==2&&
          product.at("ambiguous_combinations")==1&&product.at("closure")==true,
          "The multiplicative parameter model did not verify its parameter combination.");
#endif
    rejects([&]{
        ScalarContext context;
        context.parse("sqrt(x)^2");
        (void)executePolynomials(context,{{"entries",{"0","x"}},{"variables",{"x"}}},"differential_identifiability");
    },1);
}

void testDrivenDifferentialIdentifiability() {
    const auto analyze=[](json request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_identifiability").value();
    };
    const json input={{"entries",{"a+b*u","x"}},{"variables",{"x"}},{"parameters",{"a","b"}},
        {"input_jets",{"u","u1","u2"}},{"input_jet_columns",3}};
#ifdef PENTA_HAVE_FLINT
    const auto excited=analyze(input);
    ScalarContext proof;
    check(excited["closure_reason"]=="full_rank"&&excited["identified_parameters"]==2&&
          excited["unknown_count"]==3&&excited["input_count"]==1&&excited["state_rank"]==1&&
          excited["rank_by_order"]==json({1,2,3})&&equal(proof,excited["entries"][2],"b*u1")&&
          !excited["regularity_conditions"].empty(),
          "Known input jets did not supply the expected generic excitation rank or regularity evidence.");
    auto exhausted=input;
    exhausted["input_jets"]={"u","u1"};
    exhausted["input_jet_columns"]=2;
    const auto limited=analyze(exhausted);
    check(limited["derivative_order"]==1&&limited["closure"]==false&&
          limited["closure_reason"]=="input_jet_limit"&&limited["identified_parameters"]==0&&
          limited["parameter_statuses"][0]["status"]=="unresolved_beyond_order",
          "Missing higher input jets must leave finite ambiguity unresolved.");
    auto ambiguous=input;
    ambiguous["entries"]={"(a+b)*u","x"};
    ambiguous["combinations"]={"a+b","a"};
    const auto closed=analyze(ambiguous);
    check(closed["closure_reason"]=="lie_closed"&&closed["closure"]==true&&closed["generic_rank"]==2&&
          closed["identified_combinations"]==1&&closed["ambiguous_combinations"]==1&&
          closed["parameter_statuses"][0]["status"]=="locally_ambiguous",
          "The unidentifiable driven parameter split must persist after verified span closure.");
    const auto timed=analyze({{"entries",{"a","t*x"}},{"variables",{"x"}},
                               {"parameters",{"a"}},{"time","t"}});
    check(timed["closure_reason"]=="full_rank"&&timed["has_explicit_clock"]==1&&timed["unknown_count"]==2&&
          equal(proof,timed["entries"][1],"x+a*t"),"The independent clock derivative was not included exactly.");
    const auto distinctInputs=analyze({{"entries",{"0","a*u+b*v"}},{"variables",{"x"}},{"parameters",{"a","b"}},
                                       {"input_jets",{"u","u1","v","v1"}},{"input_jet_columns",2}});
    check(distinctInputs["input_count"]==2&&distinctInputs["identified_parameters"]==2&&
          equal(proof,distinctInputs["entries"][1],"a*u1+b*v1"),
          "Two known input rows were not differentiated independently.");
#endif
    const auto cancelled=analyze({{"entries",{"u/u","x"}},{"variables",{"x"}},
                                   {"input_jets",{"u"}},{"input_jet_columns",1}});
    check(cancelled["closure_reason"]=="full_rank"&&!cancelled["domain_conditions"].empty(),
          "A cancelled known-input pole was lost from the domain certificate.");
    auto invalid=input;
    invalid["entries"]={"u1/u1","x"};
    rejects([&]{(void)analyze(invalid);},1);
    invalid=input;
    invalid["time"]="u";
    rejects([&]{(void)analyze(invalid);},1);
    invalid=input;
    invalid["input_jet_columns"]=2;
    rejects([&]{(void)analyze(invalid);},1);
}

void testDifferentialBranches() {
    const auto analyze=[](json request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_eliminate").value();
    };
    const json stationary={{"entries",{"a*x","x^2"}},{"variables",{"x"}},{"parameters",{"a"}},
        {"jets",{"y","dy"}},{"jet_columns",2},{"branch",{"a"}}};
    const auto report=analyze(stationary);
    check(report.at("branch_status")=="verified_invariant_branch"&&
          report.at("branch_constraint_count")==1&&report.at("evidence")=="exact_branch_invariance_and_substitution_checked"&&
          report.at("branch_conditions").at(0).at("relation")=="zero",
          "The singular stationary parameter branch was not verified.");
    check(report.at("branch_lie_derivative_numerators").at(0)=="0"&&
          report.at("localized_branch_basis").size()==1&&!report.at("membership_certificates").empty(),
          "The invariant branch report omitted its exact certificates.");
    {
        ScalarContext context;
        const auto checked=executePolynomials(context,
            {{"entries",{"dy"}},{"variables",{"a","y","dy"}},{"rhs",report.at("entries")}},"ideal_reduce").value();
        check(checked.at("member")==true,"The stationary branch did not eliminate to a zero output derivative.");
    }
    const auto empty=analyze({{"entries",{"1/x","x"}},{"variables",{"x"}},
        {"jets",{"y","dy"}},{"jet_columns",2},{"branch",{"x"}}});
    check(empty.at("outcome")=="no_admissible_branch"&&empty.at("branch_status")=="incompatible_domain"&&
          empty.at("entries").empty()&&!empty.at("domain_conditions").empty(),
          "Localization must keep the pole excluded and refuse to project from an empty branch.");

    const auto near=analyze({{"entries",{"0","1/x"}},{"variables",{"x"}},
        {"jets",{"y","dy"}},{"jet_columns",2},
        {"branch",{"x-1/1000000000000000000000000000000"}}});
    check(near.at("outcome")=="certified_relations"&&near.at("branch_status")=="verified_invariant_branch",
          "A nonzero exact branch arbitrarily close to the pole was incorrectly excluded.");
    {
        ScalarContext context;
        const auto checked=executePolynomials(context,{{"entries",{"y-1000000000000000000000000000000"}},
            {"variables",{"y","dy"}},{"rhs",near.at("entries")}},"ideal_reduce").value();
        check(checked.at("member")==true,"The near-pole symbol did not retain its exact large reciprocal.");
    }

    const auto held=analyze({{"entries",{"-x","x"}},{"variables",{"x"}},
        {"jets",{"y","dy"}},{"jet_columns",2},{"branch",{"x^2"}}});
    check(held.at("branch_status")=="verified_invariant_branch"&&held.at("relation_count")>=2,
          "A flow preserving a nonreduced constraint should certify its supplied ideal.");
    rejects([&]{(void)analyze({{"entries",{"1","x"}},{"variables",{"x"}},
        {"jets",{"y","dy"}},{"jet_columns",2},{"branch",{"x"}}});},1);
    rejects([&]{(void)analyze({{"entries",{"u*x","x"}},{"variables",{"x"}},
        {"input_jets",{"u","du"}},{"jets",{"y","dy"}},{"jet_columns",2},{"branch",{"u"}}});},1);
}

void testTimeDependentJetElimination() {
    const auto solve=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_eliminate").value();
    };
    const json timed={{"variables",{"x"}},{"time","t"},{"jet_columns",3},{"input_jets",{"u","u1","u2"}},
        {"jets",{"y","y1","y2"}},{"entries",{"t*u","t*x"}},
        {"verify_relations",{"t*y1-y-t^3*u","y2-3*t*u-t^2*u1","y2-2*t*u-t^2*u1"}}};
    const auto result=solve(timed);
    check(result.at("outcome")=="certified_relations"&&result.at("time_symbol")=="t"&&
          result.at("retained_variables").at(0)=="t"&&result.at("verified_relation_count")==2&&
          result.at("nonzero_residual_count")==1,
          "The retained clock or external-input chain rule was lost.");
    const auto wrong=result.at("checked_relations").at(2);
    ScalarContext context;
    check(wrong.at("status")=="nonzero_algebraic_residual"&&
          equal(context,wrong.at("residual_numerator"),"t*u")&&wrong.at("residual_denominator")=="1",
          "A wrong clock-dependent output equation was accepted or its residual lost.");
    auto undeclared=timed;
    undeclared.erase("time");
    rejects([&]{(void)solve(undeclared);},1);
    auto repeated=timed;
    repeated["time"]="x";
    rejects([&]{(void)solve(repeated);},1);
    auto hidden=timed;
    hidden["verify_relations"]={"x-y"};
    rejects([&]{(void)solve(hidden);},1);
    auto guardedCandidate=timed;
    guardedCandidate["verify_relations"]={"y/y-1"};
    rejects([&]{(void)solve(guardedCandidate);},1);

    json branch={{"variables",{"x"}},{"time","t"},{"jet_columns",2},{"jets",{"y","y1"}},
        {"entries",{"1","x"}},{"branch",{"x-t"}},{"verify_relations",{"y-t","y1-1"}}};
    const auto invariant=solve(branch);
    check(invariant.at("branch_status")=="verified_invariant_branch"&&invariant.at("verified_relation_count")==2,
          "The moving invariant branch was not checked by the full time derivative.");
    branch["entries"]={"0","x"};
    rejects([&]{(void)solve(branch);},1);

    const json rational={{"variables",{"x"}},{"time","t"},{"jet_columns",2},{"jets",{"y","y1"}},
        {"entries",{"0","x/t"}},{"verify_relations",{"t*y1+y"}}};
    const auto localized=solve(rational);
    check(localized.at("verified_relation_count")==1&&localized.contains("localizer_variable")&&
          localized.at("localization_factor")!="1"&&!localized.at("domain_conditions").empty(),
          "The clock pole or the derivative with respect to the clock was lost.");
}

void testAffineRestrictions() {
    const auto reduce=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"restrict_affine_flow").value();
    };
    const json valid={{"variables",{"x","y","z"}},{"coordinates",{"u","v"}},{"parameters",{"a"}},
        {"embedding",{"1","1","2","0","0","1"}},{"offset",{"1","0","3"}},
        {"projection",{"0","1/2","0","0","0","1"}},
        {"entries",{"-a*y/2+(z-3)^2+(x+2-y/2-z)^2","-a*y","(z-3)^2+(a/a-1)"}}};
    const auto answer=reduce(valid);
    check(answer.at("outcome")=="invariant_affine_reduction"&&answer.at("chart_rank")==2&&
          answer.at("inverse_verified")==1&&answer.at("invariance_verified")==1,
          "The rectangular shifted chart did not produce an exact reduction.");
    ScalarContext context;
    check(equal(context,answer.at("entries").at(0),"-a*u")&&
          equal(context,answer.at("entries").at(1),"v^2")&&
          equal(context,answer.at("embedding_map").at("entries").at(0),"1+u+v")&&
          equal(context,answer.at("coordinate_map").at("entries").at(0),"y/2")&&
          equal(context,answer.at("coordinate_map").at("entries").at(1),"z-3"),
          "Reduced flow, embedding, or reconstruction was transposed or incorrectly shifted.");
    check(answer.at("invariance_residual").at("entries")==json({"0","0","0"})&&
          !answer.at("parameter_conditions").empty()&&answer.at("conditions")==answer.at("parameter_conditions"),
          "The verified residual or canceled parameter guard was lost.");

    auto noninvariant=valid;
    noninvariant["entries"][0]="1-a*y/2+(z-3)^2+(x+2-y/2-z)^2";
    const auto failure=reduce(noninvariant);
    check(failure.at("outcome")=="chart_not_invariant"&&!failure.contains("entries")&&
          failure.at("invariance_residual").at("entries").at(0)=="1",
          "The off-image normal velocity was incorrectly reported as a reduced field.");

    auto wrongProjection=valid;
    wrongProjection["projection"][1]="1";
    rejects([&]{(void)reduce(wrongProjection);},1);
    auto reducedInOriginal=valid;
    reducedInOriginal["entries"][0]="u";
    rejects([&]{(void)reduce(reducedInOriginal);},1);
    auto stateGuard=valid;
    stateGuard["entries"][2]="(z-3)^2+(x/x-1)";
    rejects([&]{(void)reduce(stateGuard);},1);
}

void testTimeDependentLieSymmetry() {
    const auto verify=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"verify_lie_symmetry").value();
    };
    json stateTime={{"variables",{"x"}},{"time","t"},{"entries",{"t"}},
                    {"generator",{"t*x+1"}},{"time_component","x"}};
    const auto checked=verify(stateTime);
    check(checked.at("outcome")=="verified_point_symmetry"&&checked.at("symmetry_verified")==1&&
          checked.at("nonzero_characteristic")==1&&checked.at("entries")==json({"0"})&&
          checked.at("characteristic").at("entries")==json({"1"}),
          "The nontrivial generator with a state-dependent time component failed the exact test.");
    stateTime["generator"]={"t*x+t"};
    const auto wrong=verify(stateTime);
    check(wrong.at("outcome")=="nonzero_determining_residual"&&wrong.at("symmetry_verified")==0&&
          wrong.at("entries")==json({"1"}),
          "A false Lie generator passed or the exact determining residual was lost.");
    stateTime["generator"]={"t*x"};
    check(verify(stateTime).at("outcome")=="verified_tangent_generator",
          "A flow-tangent reparameterization was classified as transverse.");
    stateTime["generator"]={"0"};
    stateTime.erase("time_component");
    check(verify(stateTime).at("outcome")=="zero_generator",
          "The zero infinitesimal generator was classified as a nontrivial symmetry.");

    json rational={{"variables",{"x"}},{"time","t"},{"entries",{"x/t"}},
                   {"generator",{"0"}},{"time_component","t"}};
    const auto scaled=verify(rational);
    check(scaled.at("outcome")=="verified_point_symmetry"&&!scaled.at("domain_conditions").empty()&&
          scaled.at("conditions").size()==scaled.at("characteristic").at("conditions").size(),
          "The rational time-scaling symmetry lost the shared clock exclusion.");
    rational["time_component"]="1";
    const auto mistranslation=verify(rational);
    ScalarContext context;
    check(mistranslation.at("symmetry_verified")==0&&
          equal(context,mistranslation.at("entries").at(0),"x/t^2"),
          "The false rational clock translation lost the exact signed residual.");
    rational["time"]="x";
    rejects([&]{(void)verify(rational);},1);

    const json vector={{"variables",{"x","y"}},{"time","t"},{"parameters",{"a"}},
                       {"entries",{"y+(a/a-1)","0"}},{"generator",{"x","y"}}};
    const auto scale=verify(vector);
    check(scale.at("outcome")=="verified_point_symmetry"&&scale.at("entries")==json({"0","0"})&&
          !scale.at("domain_conditions").empty(),
          "The spatial generator or canceled parameter exclusion was not retained in two states.");
}

void testDifferentialElimination() {
    const auto solve=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"differential_eliminate").value();
    };
    const auto implied=[](const json& report,const char* relation) {
        ScalarContext context;
        const auto normal=executePolynomials(context,{{"entries",{relation}},{"rhs",report.at("entries")},
            {"variables",report.at("retained_variables")}},"ideal_reduce");
        return normal&&equal(context,normal->at("entries").at(0),"0");
    };

    json nonlinear={{"entries",{"x^2","x^2"}},{"variables",{"x"}},
                    {"jets",{"y","y1"}},{"jet_columns",2}};
    const auto equation=solve(nonlinear);
    check(equation.at("evidence")=="exact_substitution_checked"&&equation.at("relation_count")==1&&
          implied(equation,"y1^2-4*y^3"),"Nonlinear implicit differential equation was lost.");

    json forced={{"entries",{"a*u*x","x^2"}},{"variables",{"x"}},
                 {"parameters",{"a"}},{"input_jets",{"u","u1","u2"}},
                 {"jets",{"y","y1","y2"}},{"jet_columns",3}};
    const auto inputOutput=solve(forced);
    check(inputOutput.at("derivative_order")==2&&implied(inputOutput,"y1-2*a*u*y")&&
          implied(inputOutput,"y2-2*a*u1*y-4*a^2*u^2*y"),
          "Input differentiation or a constant parameter was lost.");

    json rational={{"entries",{"1/x+(x-1)/(x-1)-1","x"}},{"variables",{"x"}},
                   {"jets",{"y","y1"}},{"jet_columns",2}};
    const auto localized=solve(rational);
    check(implied(localized,"y*y1-1")&&localized.contains("localizer_variable")&&
          localized.at("domain_conditions").size()>=2&&localized.at("conditions").empty(),
          "Rational localization lost a denominator, a cancelled pole or an output relation.");
    check(localized.at("membership_certificates").at(0).size()==localized.at("defining_generators").size(),
          "A projected relation lost its defining-generator certificate.");

    const auto observations=solve({{"entries",{"x","x","x^2"}},{"variables",{"x"}},
                                   {"jets",{"y","z"}},{"jet_columns",1}});
    check(implied(observations,"z-y^2"),"Two observations lost their order-zero relation.");

    const auto pentarnionCoordinates=solve({
        {"entries",{"-p0","-p1","-p2","-p3","-p4","p0^2+p1^2+p2^2+p3^2+p4^2"}},
        {"variables",{"p0","p1","p2","p3","p4"}},{"jets",{"y","y1","y2"}},{"jet_columns",3}});
    check(pentarnionCoordinates.at("derivative_order")==2&&implied(pentarnionCoordinates,"y1+2*y")&&
          implied(pentarnionCoordinates,"y2-4*y"),"The five-coordinate quadratic observation was not eliminated.");

    nonlinear["jets"]={"y"};
    nonlinear["jet_columns"]=1;
    const auto noRelation=solve(nonlinear);
    check(noRelation.at("outcome")=="no_relation_at_declared_order"&&noRelation.at("entries").empty(),
          "The zeroth-order projection should have an empty ideal.");
    nonlinear["jets"]={"x"};
    rejects([&]{(void)solve(nonlinear);},1);
    forced["entries"]={"u1","x"};
    rejects([&]{(void)solve(forced);},1);

    ScalarContext interrupted(false,[](std::size_t){throw Error(6,"cancelled by test host");});
    rejects([&]{(void)executePolynomials(interrupted,rational,"differential_eliminate");},6);
}

void testDiagonalLyapunovSearch() {
    const auto search=[](json settings,const json& field=json{"-x+x^3"},const json& states=json{"x"}) {
        ScalarContext context;
        return run(context,"search_diagonal_lyapunov",field,states,std::move(settings));
    };
    const json local={{"weights",{{"1/2"},{"1"},{"2"}}},{"equilibrium",{"0"}},
        {"lower",{"-1/2"}},{"upper",{"1/2"}},{"level","1/8"},
        {"positive_margin","1"},{"decrease_margin","3/2"}};
    const auto cubic=search(local);
    check(cubic.at("selected_candidate")==2&&cubic.at("candidates_tested")==2&&
          cubic.at("candidates_total")==3&&cubic.at("decrease_identity_verified")==true&&
          cubic.at("verification")=="algebraic_certificate_verified"&&
          cubic.at("certificate_options").at("decrease_squares")==json{{"2","1","x"}},
          "The cubic search did not construct and verify the symmetric-box squares.");
    check(cubic.at("search_log").at(0).at("status")=="insufficient_positive_margin",
          "The first failed weight row lost its reason.");

    const json translated={{"weights",json::array({json::array({"2","3"})})},{"equilibrium",{"1","-1"}},
        {"lower",{"0","-3"}},{"upper",{"3","0"}},{"level","1/2"},
        {"positive_margin","1"},{"decrease_margin","2"}};
    const auto linear=search(translated,{"1-x","-1-y"},{"x","y"});
    check(linear.at("selected_candidate")==1&&linear.at("level_inside_box")==true&&
          linear.at("positive_identity_verified")==true&&linear.at("decrease_identity_verified")==true,
          "The centered two-state search did not verify monomial squares on asymmetric box axes.");
    const auto wrongEquilibrium=search(translated,{"2-x","-1-y"},{"x","y"});
    check(wrongEquilibrium.at("outcome")=="not_equilibrium"&&wrongEquilibrium.at("candidates_tested")==0,
          "The search proceeded at a nonstationary point.");

    auto boundary=local;
    boundary["level"]="1/4";
    const auto touching=search(boundary);
    check(touching.at("outcome")=="level_not_strictly_inside"&&touching.at("candidates_tested")==0,
          "A level touching the strict box boundary was reported as certified.");
    const auto odd=search(local,{"-x+x^2"});
    check(odd.at("outcome")=="search_exhausted"&&odd.at("candidates_tested")==3&&
          odd.at("selected_candidate")==0&&odd.at("entries").empty()&&
          odd.at("search_log").at(1).at("status")=="odd_residual_monomial",
          "An unsupported odd residual lost the finite-family exhaustion reason.");
    const auto unmatched=search(local,{"-x+5*x^3"});
    check(unmatched.at("outcome")=="search_exhausted"&&
          unmatched.at("search_log").at(1).at("status")=="unmatched_negative_even_monomial",
          "An underfunded negative term produced an invalid box witness.");
    auto badWeight=local;
    badWeight["weights"][2][0]="0";
    rejects([&]{(void)search(badWeight);},1);
    rejects([&]{(void)search(local,{"-x+x^3+(x/x-1)"});},1);
}

void testRegionalLyapunov() {
    const json valid={{"candidate","x^2"},{"equilibrium",{"0"}},{"lower",{"-1/2"}},{"upper",{"1/2"}},
        {"level","1/8"},{"positive_margin","1"},{"decrease_margin","3/2"},{"decrease_squares",{{"2","1","x"}}}};
    const auto verify=[](json data,const json& field=json{"-x+x^3"},const json& variables=json{"x"}) {
        ScalarContext context;
        return run(context,"verify_regional_lyapunov",field,variables,std::move(data));
    };
    const auto accept=verify(valid);
    check(accept.at("outcome")=="certified_invariant_attracting_sublevel"&&
          accept.at("boundary_lower_bound")=="(1/4)"&&accept.at("entries").at(2)=="0"&&
          accept.at("entries").at(3)=="0","The exact scalar box witness did not prove the expected sublevel.");

    auto falseIdentity=valid;
    falseIdentity["decrease_squares"][0][0]="1";
    const auto refused=verify(falseIdentity);
    check(refused.at("outcome")=="certificate_not_verified"&&!refused.at("decrease_identity_verified").get<bool>()&&
          refused.at("entries").at(3)!="0","A false derivative witness was accepted.");
    auto excessiveLevel=valid;
    excessiveLevel["level"]="1/4";
    const auto boundary=verify(excessiveLevel);
    check(!boundary.at("level_inside_box").get<bool>()&&boundary.at("decrease_identity_verified").get<bool>()&&
          boundary.at("verification")=="unchecked","A boundary-touching level generated a trapping claim.");
    auto falseWeight=valid;
    falseWeight["decrease_squares"][0][0]="-2";
    rejects([&]{(void)verify(falseWeight);},1);
    auto falseIndex=valid;
    falseIndex["decrease_squares"][0][1]="2";
    rejects([&]{(void)verify(falseIndex);},1);
    rejects([&]{(void)verify(valid,{"-x+x^3+(x/x-1)"});},1);

    const json shifted={{"candidate","2*(x-1)^2+(y+1)^2"},{"equilibrium",{"1","-1"}},
        {"lower",{"0","-3"}},{"upper",{"3","0"}},{"level","1/2"},
        {"positive_margin","1"},{"decrease_margin","2"},{"positive_squares",{{"1","0","x-1"}}},
        {"decrease_squares",{{"2","0","x-1"}}}};
    check(verify(shifted,{"1-x","-1-y"},{"x","y"}).at("outcome")=="certified_invariant_attracting_sublevel",
          "A translated two-state equilibrium failed the exact witness.");
    check(!verify(shifted,{"2-x","-1-y"},{"x","y"}).at("equilibrium_verified").get<bool>(),
          "An incorrect equilibrium was treated as stationary.");
}

void testPoissonSynthesis() {
    const auto run=[](json request) {
        ScalarContext context;
        return executePolynomials(context,request,"poisson_synthesize").value();
    };
    const auto rotation=run({{"entries",{"y","-x"}},{"variables",{"x","y"}},
                             {"hamiltonian","(x^2+y^2)/2"}});
    check(rotation["synthesis_status"]=="verified"&&rotation["unique_in_family"]==1&&
          rotation["poisson_status"]=="verified"&&rotation["hamiltonian_status"]=="matched",
          "A plane rotation must recover the unique canonical constant Poisson tensor.");
    const auto family=run({{"entries",{"0","-2","3"}},{"variables",{"x","y","z"}},
                           {"hamiltonian","x"}});
    check(family["synthesis_status"]=="verified"&&family["unique_in_family"]==0&&
          family["constant_family_dimension"]==1&&family["matrices"]["constant_directions"]["rows"]==1,
          "An underdetermined Hamiltonian must retain the homogeneous skew direction.");
    const auto multiplier=run({{"entries",{"(1+z)*y","-(1+z)*x","0"}},
        {"variables",{"x","y","z"}},{"hamiltonian","(x^2+y^2)/2"},{"casimir","z+(x^2+y^2)/2"}});
    check(multiplier["synthesis_status"]=="verified"&&multiplier["unique_in_family"]==1&&
          multiplier["casimir_status"]=="verified"&&multiplier["poisson_status"]=="verified",
          "The polynomial Casimir-multiplier tensor failed exact independent verification.");
    const auto inconsistent=run({{"entries",{"1","0"}},{"variables",{"x","y"}},{"hamiltonian","x"}});
    check(inconsistent["synthesis_status"]=="no_match_in_declared_family"&&!inconsistent.contains("entries"),
          "A field changing its Hamiltonian cannot have a skew Poisson generator.");
    const auto rationalOnly=run({{"entries",{"y","-x","0"}},{"variables",{"x","y","z"}},
                                 {"hamiltonian","z*(x^2+y^2)/2"},{"casimir","z"}});
    check(rationalOnly["synthesis_status"]=="no_match_in_declared_family",
          "A rational-only multiplier must be excluded from the polynomial family.");
    const auto free=run({{"entries",{"0","0","0"}},{"variables",{"x","y","z"}},
                         {"hamiltonian","z"},{"casimir","z"}});
    check(free["synthesis_status"]=="verified"&&free["unique_in_family"]==0&&free["free_multiplier"]==1,
          "A Hamiltonian parallel to its Casimir leaves the multiplier unrestricted.");
}

void testPlanarHopfCertificate() {
    const auto solve=[](const char* f,const char* g,const char* x="0",const char* y="0",const char* p="0") {
        ScalarContext context;
        return executePolynomials(context,{{"variables",{"x","y","p"}},{"entries",{f,g}},
            {"point",{x,y}},{"parameter_value",p}},"certify_planar_hopf").value();
    };
    const auto radical=solve("p*x-y-(x^2+y^2/2)*x","2*x+p*y-(x^2+y^2/2)*y");
    check(radical["hopf_certified"]==1&&radical["criticality"]=="supercritical"&&
          radical["frequency_squared"]=="2"&&radical["eigenvalue_crossing"]=="1"&&
          radical["radial_cubic"]=="-1"&&radical["cycle_parameter_direction"]==1,
          "Exact Hopf classification failed for irrational frequency and a stable cycle.");
    const auto moving=solve("-y+x*(x-p)-(x-p)*((x-p)^2+y^2)","x-p+x*y-y*((x-p)^2+y^2)");
    check(moving["hopf_certified"]==1&&moving["eigenvalue_crossing"]=="1"&&
          moving["equilibrium_parameter_tangent"]==json({"1","0"}),
          "The certificate must differentiate along the moving equilibrium.");
    const auto quadratic=solve("p*x-y+x^2+x*y","x+p*y");
    check(quadratic["criticality"]=="subcritical"&&quadratic["radial_cubic"]=="1/8"&&
          quadratic["cycle_parameter_direction"]==-1,
          "Quadratic terms contribute to the planar Hopf coefficient.");
    check(solve("p^2*x-y-(x^2+y^2)*x","x+p^2*y-(x^2+y^2)*y")["hopf_status"]=="degenerate_crossing",
          "A tangential spectral contact must not yield a nondegenerate Hopf certificate.");
    check(solve("p*x-y","x+p*y")["hopf_status"]=="degenerate_cubic",
          "A zero cubic coefficient must remain unresolved.");
    check(solve("-y","x","1")["hopf_status"]=="not_equilibrium","Reject a non-stationary candidate.");
    check(solve("-y","-x")["hopf_status"]=="no_nonzero_imaginary_pair","Reject a saddle.");
}

void testDynamicsSosSearch() {
    const auto solve=[](json entries,json variables,json options=json::object()) {
        ScalarContext context;
        return run(context,"search_dynamics_sos",std::move(entries),std::move(variables),std::move(options));
    };
    ScalarContext context;
    const auto globally=solve({"x+2*y","-2*x-3*y"},{"x","y"});
    check(globally.at("outcome")=="verified_global_asymptotic_stability"&&
          globally.at("iterations_used").get<unsigned>()>0&&
          globally.at("lyapunov_gram").at("rows")==2&&globally.at("decay_gram").at("rows")==2&&
          equal(context,globally.at("barrier"),globally.at("entries").at(0).get<std::string>().append("-1").c_str()),
          "The SOS solver did not discover an exact Lyapunov function for the nonnormal stable system.");
    const auto local=solve({"-x+x^3"},{"x"},{{"radius","1/2"},{"level","1/1000"}});
    check(local.at("outcome")=="verified_trapping_sublevel"&&local.at("ball_multiplier_gram").at("rows")==1&&
          local.at("radius")=="1/2"&&local.at("level")=="1/1000",
          "The joint SOS search did not certify a sublevel inside the local ball.");
    const auto unstable=solve({"x"},{"x"},{{"iterations",16}});
    check(unstable.at("outcome")=="dynamics_sos_unresolved"&&!unstable.contains("entries"),
          "An unstable equilibrium incorrectly obtained a strict Lyapunov certificate.");
    rejects([&]{(void)solve({"-x"},{"x"},{{"radius","1/2"},{"level","1"}});},1);
}

void testConicCertificateSearch() {
    const auto solve=[](const std::string& operation,json input,json variables,json options=json::object()) {
        ScalarContext context;
        return run(context,operation,std::move(input),std::move(variables),std::move(options));
    };
    const auto feasible=solve("search_affine_sdp",{"u","1","1","v"},{"u","v"},{{"rows",2},{"columns",2}});
    check(feasible.at("outcome")=="verified_feasible"&&feasible.at("iterations_used").get<unsigned>()>0&&
          feasible.at("entries").at(1)=="1","The conic solver did not compute a valid nonzero feasible point.");
    const auto infeasible=solve("search_affine_sdp",{"u","1","1","-u-1"},{"u"},{{"rows",2},{"columns",2}});
    check(infeasible.at("outcome")=="verified_infeasible"&&infeasible.at("certificate_rank").get<unsigned>()>=1,
          "The conic solver did not verify the PSD trace separator for a negative-trace pencil.");
    const auto sos=solve("search_sos",{"x^4+x^2*y^2+y^4+x^2+y^2+1"},{"x","y"});
    check(sos.at("outcome")=="verified_sos"&&sos.at("rows")==6&&sos.at("certificate_rank").get<unsigned>()>=3,
          "A genuine bivariate quartic SOS did not supply an exact positive semidefinite Gram.");
    const auto desperate=solve("search_affine_sdp",{"u","1","1","0"},{"u"},{{"rows",2},{"columns",2},{"iterations",8}});
    check(desperate.at("outcome")=="conic_search_unresolved",
          "A weakly infeasible pencil incorrectly obtained a separating or feasible witness.");
}

void testExponentialImproperQuadrature() {
#ifdef PENTA_HAVE_FLINT
    using Rational=boost::multiprecision::cpp_rational;
    const auto solve=[](const std::string& body,json options) {
        ScalarContext context;
        options["entries"]={body};
        options["variables"]={"x"};
        options["lower"]="2";
        options["rate"]="2";
        options["panels"]=512;
        return executePolynomials(context,options,"certify_exponential_integral").value();
    };
    const auto area=solve("(x-2)^2+1",{{"tolerance","1/1000"}});
    const Rational expected(3,4);
    check(area.at("outcome")=="enclosed"&&area.at("tail_target_met")==1&&
          Rational(area.at("entries").at(0).get<std::string>())<expected&&
          Rational(area.at("entries").at(1).get<std::string>())>expected,
          "Exact shifted moments and Arb did not enclose the known exponential integral.");
    const auto limited=solve("(x-2)^2+1",{{"tolerance","1/1000"},{"max_tail_doublings",0}});
    check(limited.at("outcome")=="enclosed_width_not_met"&&limited.at("tail_target_met")==0&&limited.contains("entries"),
          "An exponential tail budget incorrectly claimed its requested width.");
    const auto general=solve("1/(1+x^2)",json::object());
    check(general.at("outcome")=="enclosed"&&
          general.at("exponential_tail_data").at("denominator_degree")==2&&
          Rational(general.at("tail_cutoff").get<std::string>())>=4,
          "A nonconstant denominator did not supply its exact dyadic dominance proof.");
    const auto lowerPole=solve("-1/(x-2)",json::object());
    check(lowerPole.at("outcome")=="divergent_negative"&&!lowerPole.contains("entries"),
          "An exponential weight incorrectly regularized a pole at the lower limit.");
    const auto interior=solve("1/(x-3)",json::object());
    check(interior.at("outcome")=="domain_pole_or_exclusion"&&!interior.contains("entries"),
          "The exponential integral accepted an interior pole.");
#endif
}

void testWeightedImproperQuadrature() {
#ifdef PENTA_HAVE_FLINT
    using Rational=boost::multiprecision::cpp_rational;
    const auto solve=[](const std::string& body,json options) {
        ScalarContext context;
        options["entries"]={body};
        options["variables"]={"x"};
        options["panels"]=256;
        return executePolynomials(context,options,"certify_weighted_improper_integral").value();
    };
    const auto root=solve("1",{{"lower","0"},{"upper","1"},{"lower_exponent","-1/2"}});
    check(root.at("outcome")=="enclosed"&&Rational(root.at("entries").at(0).get<std::string>())<=2&&
          Rational(root.at("entries").at(1).get<std::string>())>=2,
          "The algebraic endpoint substitution did not enclose the expected elementary integral.");
    const auto beta=solve("1",{{"lower","0"},{"upper","1"},{"lower_exponent","-1/2"},{"upper_exponent","-1/2"}});
    check(beta.at("outcome")=="enclosed"&&Rational(beta.at("entries").at(0).get<std::string>())<Rational("3141592653589793/1000000000000000")&&
          Rational(beta.at("entries").at(1).get<std::string>())>Rational("3141592653589794/1000000000000000"),
          "The two-endpoint beta integral did not enclose pi.");
    const auto tail=solve("1/(1+x)",{{"lower","0"},{"lower_exponent","-1/2"}});
    check(tail.at("outcome")=="enclosed"&&Rational(tail.at("entries").at(0).get<std::string>())<Rational("3141592653589793/1000000000000000")&&
          Rational(tail.at("entries").at(1).get<std::string>())>Rational("3141592653589794/1000000000000000"),
          "The weighted half-line compactification did not enclose pi.");
    const auto endpointPole=solve("1/x",{{"lower","0"},{"upper","1"},{"lower_exponent","1/2"}});
    check(endpointPole.at("outcome")=="enclosed"&&endpointPole.at("weighted_endpoint_data").at("lower_valuation")=="-1/2",
          "An endpoint pole that admits a power regularization was rejected.");
    const auto divergent=solve("-1/x",{{"lower","0"},{"upper","1"}});
    check(divergent.at("outcome")=="divergent_negative"&&!divergent.contains("entries"),
          "A negative logarithmic endpoint divergence was assigned an enclosure.");
    const auto interior=solve("1/(x-1/2)",{{"lower","0"},{"upper","1"},{"lower_exponent","-1/2"}});
    check(interior.at("outcome")=="domain_pole_or_exclusion"&&!interior.contains("entries"),
          "An excluded interior pole was incorrectly accepted by endpoint substitution.");
#endif
}

void testQuarticSos() {
    const auto solve=[](const char* polynomial) {
        ScalarContext context;
        return executePolynomials(context,{{"variables",{"x"}},{"entries",{polynomial}}},"quartic_sos").value();
    };
    const auto positive=solve("x^4-x^2+1");
    check(positive["sos_status"]=="verified_sos"&&positive["rational_gram"]==1&&
          positive["coverage_complete"]==1&&positive["entries"].size()==9,
          "An exact rational Gram matrix must certify a positive quartic.");
    const auto boundary=solve("(x^2-2)^2");
    check(boundary["sos_status"]=="verified_sos"&&boundary["rational_gram"]==1&&
          boundary["gram_feasible_kind"]=="singleton"&&boundary["gram_parameter"]=="-2",
          "The rank-deficient singleton Gram must still certify a square.");
    check(solve("x^4-x^2")["sos_status"]=="not_nonnegative",
          "Infeasible Gram conditions must exclude a sign-changing quartic.");
    check(solve("x^3")["sos_status"]=="not_nonnegative",
          "An odd degree polynomial cannot be globally nonnegative.");
    check(solve("0")["sos_status"]=="verified_sos","The zero Gram must certify the zero polynomial.");
}

void testAffineSdpLine() {
    using Rational=boost::multiprecision::cpp_rational;
    const auto solve=[](json matrix,unsigned order,const char* coefficient="1") {
        ScalarContext context;
        return executePolynomials(context,{{"variables",{"t"}},{"rows",order},{"columns",order},
            {"entries",std::move(matrix)},{"objective",coefficient}},"affine_sdp_line").value();
    };
    const auto irrational=solve({"t","1","1","t+1"},2);
    check(irrational["coverage_complete"]==1&&irrational["feasible_kind"]=="lower_bounded"&&
          irrational["has_optimal_interval"]==1&&irrational["solution_status"]=="optimal"&&
          irrational["principal_minors"].size()==3,
          "The exact search must certify the algebraic minimum of a nondiagonal PSD pencil.");
    const Rational lo(irrational["entries"][0].get<std::string>()),hi(irrational["entries"][1].get<std::string>());
    check(lo>0&&lo*lo+lo<1&&hi*hi+hi>1&&hi-lo<=Rational("1/4294967296"),
          "The certified minimizer interval must isolate the positive root.");
    const auto bounded=solve({"t","0","0","1-t"},2,"-1");
    const Rational low(bounded["entries"][0].get<std::string>()),high(bounded["entries"][1].get<std::string>());
    check(bounded["feasible_kind"]=="closed_interval"&&low<-1&&high>-1,
          "A negative objective must use the rightmost feasible endpoint.");
    check(solve({"t","0","0","-t"},2)["feasible_kind"]=="singleton",
          "The exact point-only feasible set must survive boundary classification.");
    check(solve({"t","1","1","0"},2)["solution_status"]=="infeasible",
          "A negative determinant must exclude the entire line.");
    check(solve({"1"},1)["solution_status"]=="unbounded_below",
          "The entire real line with nonzero objective is unbounded.");
    const auto flat=solve({"1"},1,"0");
    check(flat["solution_status"]=="constant_objective"&&flat["entries"]==json({"0","0"}),
          "A zero objective must preserve the exact constant minimum.");
}

void testPoissonPotentialSynthesis() {
    const auto run=[](json request) {
        ScalarContext context;
        return executePolynomials(context,request,"poisson_synthesize").value();
    };
    json spatial={{"variables",{"x","y","z"}},{"entries",{"(x+z)*y","-(x+z)*x","-y*z"}},
                  {"hamiltonian","(x^2+y^2)/2"},{"casimir_degree",2}};
    const auto discovered=run(spatial);
    check(discovered["synthesis_status"]=="verified"&&discovered["poisson_status"]=="verified"&&
          discovered["casimir_status"]=="verified"&&discovered["hamiltonian_status"]=="matched"&&
          discovered["potential_family_dimension"]==1&&!discovered["casimir_potential"].empty()&&
          discovered["matrices"]["potential_directions"]["rows"]==1,
          "The three-dimensional quadratic potential and its homogeneous direction must be certified.");
    spatial["casimir_degree"]=1;
    check(run(spatial)["synthesis_status"]=="no_match_in_declared_family",
          "A linear Casimir potential cannot reproduce the quadratic field.");

    json planar={{"variables",{"x","y"}},{"entries",{"(1+x^2)*y","-(1+x^2)*x"}},
                 {"hamiltonian","(x^2+y^2)/2"},{"planar_polynomial",1}};
    const auto allPlanar=run(planar);
    check(allPlanar["synthesis_status"]=="verified"&&allPlanar["unique_in_family"]==1&&
          allPlanar["coverage"]=="all_planar_polynomial_poisson_tensors",
          "A nonconstant planar skew tensor must be recovered by exact division.");
    planar["hamiltonian"]="x^3/3";
    planar["entries"]={"0","-x"};
    check(run(planar)["synthesis_status"]=="no_match_in_declared_family",
          "A rational-only planar multiplier must be excluded.");
    planar["hamiltonian"]="0";
    planar["entries"]={"0","0"};
    check(run(planar)["free_multiplier"]==1,
          "The zero planar target with constant energy allows an arbitrary skew polynomial.");
}

void testPoissonStructure() {
    const auto compute=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"poisson_structure").value();
    };
    json top={{"entries",{"0","z","-y","-z","0","x","y","-x","0"}},
        {"variables",{"x","y","z"}},{"rows",3},{"columns",3},
        {"hamiltonian","(x^2+2*y^2+3*z^2)/2"},{"dynamics",{"-y*z","2*z*x","-x*y"}},
        {"casimirs",{"x^2+y^2+z^2","x"}},{"degree",2}};
    const auto checked=compute(top);
    check(checked.at("poisson_status")=="verified"&&checked.at("hamiltonian_status")=="matched"&&
          checked.at("casimir_status")=="mismatch"&&checked.at("casimir_verified")==json::array({true,false}),
          "Euler top exact Poisson structure or individual Casimir verification failed.");
    const auto expectedTriples=json::array({{1,2,3}});
    check(checked.at("jacobi_triples")==expectedTriples&&checked.at("casimir_dimension")==1,
          "Jacobi component ordering or degree-two Casimir dimension changed.");

    top.erase("hamiltonian");
    top.erase("casimirs");
    const auto recovered=compute(top);
    ScalarContext verification;
    const auto& residual=recovered.at("matrices").at("field_residual").at("entries");
    const auto& basis=recovered.at("matrices").at("casimir_basis").at("entries");
    check(recovered.at("search_status")=="completed"&&recovered.at("hamiltonian_status")=="matched"&&
          std::all_of(residual.begin(),residual.end(),[&](const auto& entry){return equal(verification,entry,"0");})&&
          basis.size()==1&&equal(verification,basis.at(0),"x^2+y^2+z^2"),
          "Bounded Hamiltonian recovery or the exact Casimir basis failed.");
    top["degree"]=1;
    const auto tooLow=compute(top);
    check(tooLow.at("hamiltonian_status")=="no_match_within_degree"&&tooLow.at("casimir_dimension")==0,
          "A failed linear ansatz must not claim a Hamiltonian or nonconstant Casimir.");

    top["entries"]={"0","x","0","-x","0","y","0","-y","0"};
    const auto invalid=compute(top);
    check(invalid.at("poisson_status")=="jacobi_failed"&&invalid.at("search_status")=="not_poisson"&&
          equal(verification,invalid.at("matrices").at("jacobi_residual").at("entries").at(0),"x"),
          "A skew matrix with nonzero Jacobi tensor was accepted.");
    top["entries"][0]="1";
    const auto nonskew=compute(top);
    check(nonskew.at("poisson_status")=="not_skew"&&!nonskew.at("matrices").contains("jacobi_residual"),
          "A nonskew tensor was accepted.");

    const auto rational=compute({{"entries",{"0","1/x","-1/x","0"}},{"variables",{"x","y"}},
        {"rows",2},{"columns",2},{"hamiltonian","y"}});
    check(rational.at("poisson_status")=="verified"&&rational.at("hamiltonian_status")=="constructed"&&
          rational.at("conditions").size()==1&&rational.at("conditions").at(0).at("expression")=="x",
          "A rational Poisson tensor must retain its pole exclusion.");
}

void testPolynomialParametricPrimeCover() {
    const auto solve=[](json entries,json maps,json variables,json parameters) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(variables)},
            {"parameter_maps",std::move(maps)},{"map_parameters",std::move(parameters)}},"ideal_decompose").value();
    };
    const json vars={"x","y","z"}, t={"t"};
    const json equations={"x^4-(z+1)^5","y^6-(z+1)^7"};
    const json maps=json::array({json::array({"t^15","t^14","t^12-1"}),json::array({"t^15","-t^14","t^12-1"})});
    const auto cover=solve(equations,maps,vars,t);
    check(cover.at("complete")==1&&cover.at("component_count")==2&&
          cover.at("decomposition_method")=="verified_polynomial_parametric_cover"&&
          cover.at("component_intersection_verified")==true,
          "The two polynomial curve maps did not reconstruct their coupled rational ideal.");
    const auto one=solve(equations,json::array({maps.front()}),vars,t);
    check(one.at("complete")==0&&one.at("component_count")==0&&
          one.at("outcome")=="parametric_cover_not_equal",
          "A map covering only one component was reported as complete.");
    const auto invalid=solve({"x*y-1"},json::array({json::array({"t","t"})}),{"x","y"},t);
    check(invalid.at("complete")==0&&invalid.at("outcome")=="parametric_map_not_in_variety",
          "A map violating the input equations was accepted.");
    const auto zero=solve({"0"},json::array({json::array({"t"}),json::array({"2*t"})}),{"x"},t);
    check(zero.at("complete")==1&&zero.at("component_count")==1&&zero.at("entries")==json::array({"1","0"}),
          "Repeated maps with zero kernel were not safely deduplicated.");
}

void testRegularChains() {
    const auto solve=[](json entries,json coordinates) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",entries},{"variables",coordinates}},
                                  "regular_chains").value();
    };
    const auto large=solve({"x^37-t^41","y^43-t^47"},{"x","y","t"});
    check(large["complete"]==1&&large["chain_count"]==1&&large["rows"]==2&&
          large["initials"]["entries"]==json({"1","1","1","1"}),
          "A two-equation high-degree monic triangular tower lost its regular chain.");
    const auto chart=solve({"x*y-1"},{"x","y"});
    check(chart["complete"]==1&&chart["chain_count"]==1&&chart["initials"]["entries"]==json({"1","y"}),
          "The nonconstant initial in an already-saturated graph was lost.");
    const auto split=solve({"x*y"},{"x","y"});
    check(split["complete"]==1&&split["chain_count"]==2&&split["split_attempts"]==1&&
          split["saturated_ideals"]["entries"]==json({"1","x","2","y"}),
          "The x*y scheme did not reconstruct the exact open/closed partition.");
    const auto nilpotent=solve({"x^2","x*y","y^2"},{"x","y"});
    check(nilpotent["complete"]==1&&nilpotent["unresolved_count"]==0&&nilpotent["chain_count"]==2&&
          nilpotent["saturated_ideals"]["rows"]==4,
          "The nontriangular monomial staircase did not recover both pure-power chains.");
    const auto translated=solve({"(x-1)^2","(x-1)*(y+2)","(y+2)^2"},{"x","y","z"});
    check(translated["complete"]==1&&translated["chain_count"]==2&&translated["unresolved_count"]==0&&
          translated["initials"]["entries"]==json::array({"1","1","1","1","2","1","2","1"}),
          "The nonmonomial translated thickened line lost its exact chains.");
    const auto whole=solve({"0"},{"x","y"});
    check(whole["complete"]==1&&whole["chain_count"]==1&&whole["entries"]==json({"1","0"}),
          "The zero ideal must admit the empty regular chain.");
    const auto empty=solve({"x","x-1"},{"x","y"});
    check(empty["complete"]==1&&empty["chain_count"]==0&&empty["rows"]==0,
          "The unit ideal must be the empty intersection of chains.");
    rejects([&]{solve({"x/y"},{"x","y"});},1);
}

void testMonicToricPrimary() {
    const auto solve=[](json entries,json coordinates) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",entries},{"variables",coordinates}},
                                  "ideal_decompose").value();
    };
    const auto tower=solve({"x^37-t^41","y^43-t^47"},{"x","y","t"});
    check(tower["complete"]==1&&tower["component_count"]==1&&
          tower["decomposition_method"]=="monic_toric_tower_prime"&&
          tower["toric_scale"]==1591&&tower["toric_exponents"]==json({{1763},{1739},{1591}})&&
          tower["radical_components"]["entries"]==tower["entries"],
          "The high-degree toric tower lost its prime certificate or coordinate images.");
    const auto multiple=solve({"x^4-a^2*b","y^3-a^2*b^3"},{"x","y","a","b"});
    check(multiple["complete"]==1&&multiple["decomposition_method"]=="monic_toric_tower_prime"&&
          multiple["toric_exponents"]==json({{6,3},{8,12},{12,0},{0,12}}),
          "The residue certificate must use all the free coordinates.");
    const auto sharedDegree=solve({"x^2-t^3","y^2-t"},{"x","y","t"});
    check(sharedDegree["decomposition_method"]!="monic_toric_tower_prime",
          "Noncoprime tower degrees were incorrectly certified by the toric route.");
    const auto nonsaturated=solve({"x^2-t^2","y^3-t"},{"x","y","t"});
    check(nonsaturated["decomposition_method"]!="monic_toric_tower_prime",
          "A nonprimitive binomial relation was incorrectly certified by the toric route.");
}

void testDependentPolynomialDensityShapley() {
    using Rational=boost::multiprecision::cpp_rational;
    const auto solve=[](const std::string& response,json options) {
        ScalarContext context;
        return run(context,"shapley_polynomial_density",{response},{"x","y"},std::move(options));
    };
    const auto exact=solve("x*y+x^2",{{"density","1+x*y/2"},{"lower",{"-1","-1"}},{"upper",{"1","1"}}});
    check(exact.at("outcome")=="attributed"&&exact.at("exact_subset_count")==4&&
          exact.at("response_mean")=="7/18"&&exact.at("response_variance")=="367/1620"&&
          exact.at("entries")==json({"559/734","175/734"}),
          "The exact nonlinear input sensitivity lost the shared polynomial dependence.");
    json model={{"density","2+x+y+x*y"},{"lower",{"0","0"}},{"upper",{"1","1"}}};
    const auto enclosed=solve("x*y",model);
    check(enclosed.at("outcome")=="attribution_enclosed"&&enclosed.at("columns")==2&&
          enclosed.at("exact_subset_count")==2,
          "A nonpolynomial conditional expectation did not produce certified allocation intervals.");
    for(std::size_t i=0;i<2;++i)
        check(Rational(enclosed.at("entries").at(2*i).get<std::string>())<=Rational(1,2)&&
              Rational(enclosed.at("entries").at(2*i+1).get<std::string>())>=Rational(1,2),
              "An allocation interval excluded the exact exchangeable Shapley value.");
    model["require_exact"]=1;
    const auto refused=solve("x*y",model);
    check(refused.at("outcome")=="nonpolynomial_coalition_moment"&&!refused.contains("entries"),
          "Exact-only sensitivity published a nonpolynomial coalition approximation.");
    model["density"]="-1";
    const auto negative=solve("x*y",model);
    check(negative.at("outcome")=="negative_density_witness"&&!negative.contains("entries"),
          "A negative polynomial density obtained an attribution.");
}

void testRationalMapDimensionScaleBoxes() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](json maps) {
        ScalarContext context;
        return run(context,"certify_rational_dimension_scales",{"1","0","1","1/2","0","1","-1","0"},
            {"u","v"},{{"matrix_rows",2},{"matrix_columns",4},{"anchors",{"1","2"}},
            {"anchor_maps",std::move(maps)},{"lower",{"-1","-1"}},{"upper",{"1","1"}},{"box_depth",4}});
    };
    const auto certified=solve({"(1+u^2)/(2+v^2)","(2+2*u^2)/(2+v^2)"});
    check(certified.at("outcome")=="certified_scale_bounds"&&certified.at("boxes_checked")==16&&
          certified.at("entries").at(4)=="1/2"&&certified.at("entries").at(5)=="1/2"&&
          certified.at("reciprocal_scales").at("entries").at(4)=="2"&&
          certified.at("scale_certificate").at(3).at("root_degree")==2,
          "The dependence-aware scale enclosure lost a cancellation or a directed square-root bound.");
    const auto excluded=solve({"1/u","(2+2*u^2)/(2+v^2)"});
    check(excluded.at("outcome")=="scale_domain_unresolved"&&!excluded.contains("entries"),
          "The scale solver certified a rational map across an original pole.");
#endif
}

void testStudentTShapleyEffects() {
    const auto compute=[](const char* response,json scatter={"1","0","0","1"},json dof=6,json mean=nullptr) {
        ScalarContext context;
        json request={{"entries",{response}},{"variables",{"x","y"}},
            {"scatter",std::move(scatter)},{"dof",std::move(dof)}};
        if(!mean.is_null())request["mean"]=std::move(mean);
        return executePolynomials(context,request,"shapley_student_t").value();
    };
    const auto zeroCorrelation=compute("x^2");
    check(zeroCorrelation["response_mean"]=="3/2"&&zeroCorrelation["response_variance"]=="45/4"&&
          zeroCorrelation["entries"]==json({"49/50","1/50"})&&zeroCorrelation["subsets_evaluated"]==4&&
          zeroCorrelation["explained_variances"]["entries"]==json({"0","45/4","9/20","45/4"})&&
          zeroCorrelation["variance_contributions"]["entries"]==json({"441/40","9/40"})&&
          zeroCorrelation["scale_moments"]==json({"3/2","9/2"}),
          "A Student t input with zero linear correlation must still explain variance through the shared scale.");

    const auto shifted=compute("x",{"1","1/2","1/2","1"},6,{"2","3"});
    check(shifted["response_mean"]=="2"&&shifted["response_variance"]=="3/2"&&
          shifted["explained_variances"]["entries"]==json({"0","3/2","3/8","3/2"})&&
          shifted["entries"]==json({"7/8","1/8"}),
          "A shifted correlated Student t linear response has incorrect conditional moments.");
    const auto interaction=compute("x*y");
    check(interaction["response_mean"]=="0"&&interaction["response_variance"]=="9/2"&&
          interaction["explained_variances"]["entries"]==json({"0","0","0","9/2"})&&
          interaction["entries"]==json({"1/2","1/2"}),
          "A symmetric Student t interaction should have only joint explained variance.");
    const auto correlatedQuadratic=compute("x^2+x*y",{"1","1/2","1/2","1"});
    check(correlatedQuadratic["response_mean"]=="9/4"&&correlatedQuadratic["response_variance"]=="459/16"&&
          correlatedQuadratic["explained_variances"]["entries"]==json({"0","405/16","729/80","459/16"})&&
          correlatedQuadratic["entries"]==json({"133/170","37/170"}),
          "The Student t regression and conditional scale contributions must both enter a correlated quadratic.");

    const auto constant=compute("3/7",{"1","0","0","4"},"9/2");
    check(constant["has_effects"]==0&&constant["response_mean"]=="3/7"&&constant["entries"].empty()&&
          constant["variance_contributions"]["entries"]==json({"0","0"}),
          "A constant Student t response must leave normalized effects undefined.");

    rejects([&]{compute("x^2",{"1","0","0","1"},4);},1);
    rejects([&]{compute("x^2",{"1","1","1","1"});},1);
    rejects([&]{compute("x^2",{"1","0","1","1"});},1);
    rejects([&]{compute("x^3");},7);
}

void testPolynomialGaussianShapleyEffects() {
    const auto compute=[](const char* response,json covariance,json mean=json(),json coordinates={"x","y"}) {
        ScalarContext context;
        json request={{"entries",{response}},{"variables",std::move(coordinates)},{"covariance",std::move(covariance)}};
        if(!mean.is_null())request["mean"]=std::move(mean);
        return executePolynomials(context,request,"shapley_gaussian_polynomial").value();
    };
    const auto correlated=compute("x^3",{"1","1/2","1/2","1"});
    check(correlated["response_mean"]=="0"&&correlated["response_variance"]=="15"&&
          correlated["entries"]==json({"59/64","5/64"})&&correlated["subsets_evaluated"]==4,
          "A nonlinear correlated Gaussian proxy lost its conditional-variance contribution.");
    check(correlated["variance_contributions"]["entries"]==json({"885/64","75/64"}),
          "Exact Gaussian absolute effects must sum to the cubic response variance.");

    const auto interaction=compute("x^2*y^2",{"1","0","0","1"});
    check(interaction["response_mean"]=="1"&&interaction["response_variance"]=="8"&&
          interaction["entries"]==json({"1/2","1/2"}),
          "The independent quartic interaction must split symmetrically.");

    const auto shifted=compute("x^3",{"1","0","0","1"},{"2","3"});
    check(shifted["response_mean"]=="14"&&shifted["response_variance"]=="303"&&
          shifted["entries"]==json({"1","0"}),
          "Exact noncentral Gaussian moments or an independent dummy coordinate regressed.");

    const auto constant=compute("3/7",{"1","1/2","1/2","1"});
    check(constant["has_effects"]==0&&constant["response_mean"]=="3/7"&&constant["entries"].empty()&&
          constant["variance_contributions"]["entries"]==json({"0","0"}),
          "A constant Gaussian response must leave normalized effects undefined.");

    rejects([&]{compute("x^3",{"1","1","1","1"});},1);
    rejects([&]{compute("x^3",{"1","0","1","1"});},1);
    rejects([&]{compute("x^5",{"1","0","0","1"});},7);
    ScalarContext cancelled(false,[](std::size_t){throw Error(6,"cancelled Gaussian Shapley test");});
    rejects([&]{executePolynomials(cancelled,{{"entries",{"x^3"}},{"variables",{"x"}},
        {"covariance",{"1"}}},"shapley_gaussian_polynomial");},6);
}

void testFiniteShapleyEffects() {
    const auto compute=[](json support,json weights,json response,std::size_t columns) {
        ScalarContext context;
        return executePolynomials(context,{{"rows",weights.size()},{"columns",columns},{"entries",std::move(support)},
            {"weights",std::move(weights)},{"response",std::move(response)}},"shapley_finite").value();
    };
    const json support={"0","0","0","1","1","0","1","1"};
    const json positive={"3","1","1","3"},direct={"0","0","1","1"};
    const auto correlated=compute(support,positive,direct,2);
    check(correlated["verification"]=="exact_conditional_variances_checked"&&
          correlated["response_variance"]=="1/4"&&correlated["entries"]==json({"7/8","1/8"})&&
          correlated["variance_contributions"]["entries"]==json({"7/32","1/32"})&&
          correlated["subsets_evaluated"]==4,
          "An exact correlated predictor lost its information-sharing effect or variance sum.");

    const auto nonlinear=compute(support,{"1","1","1","1"},{"0","0","0","1"},2);
    check(nonlinear["response_variance"]=="3/16"&&nonlinear["entries"]==json({"1/2","1/2"})&&
          nonlinear["variance_contributions"]["entries"]==json({"3/32","3/32"}),
          "The exact finite Shapley calculation failed on a tabulated interaction.");
    const auto dummy=compute({"0","0","7","0","1","7","1","0","7","1","1","7"},positive,direct,3);
    check(dummy["entries"]==json({"7/8","1/8","0"})&&dummy["subsets_evaluated"]==8,
          "Adding a constant coordinate changed the attributed effects.");
    json withDuplicate=support;
    for(const auto* value:{"0","0","0","0"})withDuplicate.push_back(value);
    const auto duplicates=compute(withDuplicate,{"2","1","1","3","1","0"},{"0","0","1","1","0","99"},2);
    check(duplicates["entries"]==correlated["entries"]&&duplicates["support_size"]==4&&duplicates["zero_weight_rows"]==1,
          "Duplicate support entries or zero masses changed conditional grouping.");
    rejects([&]{compute(withDuplicate,{"2","1","1","3","1","1"},{"0","0","1","1","0","99"},2);},1);
    rejects([&]{compute(support,{"0","0","0","0"},direct,2);},1);
    rejects([&]{compute(support,{"1","-1","0","0"},direct,2);},1);

    const auto constant=compute(support,positive,{"2","2","2","2"},2);
    check(constant["outcome"]=="constant_response"&&constant["has_effects"]==0&&constant["entries"].empty()&&
          constant["response_variance"]=="0"&&constant["variance_contributions"]["entries"]==json({"0","0"}),
          "A constant response was assigned normalized effects.");

    const auto large=compute({"2^100","2^100+1"},{"1","3"},{"1/3","2/3"},1);
    check(large["support_size"]==2&&large["response_variance"]=="1/48"&&large["entries"]==json({"1"}),
          "Exact coordinate labels were collapsed through binary64 conversion.");

    ScalarContext cancelled(false,[](std::size_t){throw Error(6,"cancelled Shapley test");});
    rejects([&]{executePolynomials(cancelled,{{"rows",1},{"columns",1},{"entries",{"0"}},
        {"weights",{"1"}},{"response",{"0"}}},"shapley_finite");},6);
}

void testWideGenericPrimaryDecomposition() {
#ifdef PENTA_HAVE_FLINT
    const auto decompose=[](json entries,json variables,std::size_t projections=4) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(variables)},
            {"generic_first",1},{"max_trials",6},{"max_projections",projections}},"ideal_decompose").value();
    };
    const json variables={"x","t","u","v","w"};
    const auto high=decompose({"(x^17+t^2+u^2+v^2+w^2)*(x^17+t^2+u^2+v^2+w^2+1)"},variables);
    check(high["complete"]==1&&high["component_count"]==2&&high["generic_dimension"]==34&&
          high["generic_certificate"]=="primitive_principal_fibre"&&
          high["generic_parameter_coordinates"]==json({"t","u","v","w"})&&
          high["generic_residue_degrees"]==json({17,17}),
          "The high-degree exact generic fibre lost its two irreducible components or four parameters.");

    const auto multidependent=decompose({"x^2-t^2-u^2-v^2-w^2-1","y^2-t^2-u^2-v^2-w^2-1"},
        {"x","y","t","u","v","w"});
    check(multidependent["complete"]==1&&multidependent["component_count"]==2&&
          multidependent["generic_dimension"]==4&&multidependent["generic_parameter_coordinates"].size()==4,
          "The quotient route did not generalize to a four-parameter two-coordinate fibre.");

    const auto exceptional=decompose({"t^2*(x^2+t^2+u^2+v^2+w^2)","(x^2+t^2+u^2+v^2+w^2)^2"},variables);
    check(exceptional["complete"]==1&&exceptional["component_count"]==2&&exceptional["closed_power"]==1&&
          exceptional["closed_status"]!="not_required"&&exceptional["generic_certificate"]=="primitive_principal_fibre",
          "A nonprincipal ideal's exceptional embedded branch was lost under generic localization.");

    const auto refused=decompose({"x^65+t^2+u^2+v^2+w^2"},variables,1);
    check(refused["complete"]==0&&refused["generic_resource_limited_projections"].size()==1&&
          refused["unresolved_ideal"].size()==1,
          "A generic resource bound must retain the exact unresolved input ideal.");
#endif
}

void testMonicLaurentPrimary() {
    const auto solve=[](json entries,json coordinates) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(coordinates)},
            {"max_trials",2},{"max_projections",2}},"ideal_decompose").value();
    };
    const json coordinates={"x","y","t"};
    const auto torsion=solve({"x^6-t^7","y^6-t^7"},coordinates);
    check(torsion["complete"]==1&&torsion["component_count"]==4&&
          torsion["decomposition_method"]=="monic_laurent_cyclic_torsion"&&
          torsion["laurent_smith_invariants"]==json({1,6})&&torsion["laurent_torsion_order"]==6&&
          torsion["laurent_cyclotomic_orders"]==json({1,2,3,6})&&torsion["laurent_localizer"]=="t"&&
          torsion["radical_components"]["entries"]==torsion["entries"],
          "The dimension-36 Laurent fibre lost its rational cyclotomic prime contractions.");
    std::vector<json> primary(4,json::array());
    const auto& encoded=torsion.at("entries");
    for(std::size_t i=0;i<encoded.size();i+=2)
        primary.at(std::stoul(encoded[i].get<std::string>())-1).push_back(encoded[i+1]);
    const char* expected[]{"y-x","y+x","y^2+x*y+x^2","y^2-x*y+x^2"};
    for(std::size_t i=0;i<primary.size();++i) {
        ScalarContext context;
        check(run(context,"ideal_reduce",{expected[i]},coordinates,{{"rhs",primary[i]}})["member"]==true,
              "A cyclotomic prime does not contain the expected independent ratio equation.");
    }

    const auto torsionFree=solve({"x^2-t^3","y^2-u^3"},{"x","y","t","u"});
    check(torsionFree["complete"]==1&&torsionFree["component_count"]==1&&
          torsionFree["decomposition_method"]=="monic_laurent_tower_prime"&&
          torsionFree["laurent_torsion_order"]==1&&torsionFree["laurent_smith_invariants"]==json({1,1}),
          "Independent cusps should give one prime despite having equal tower degrees.");

    const auto elementary=solve({"x^2-t^3","y^2-t^3","z^2-t^3"},{"x","y","z","t"});
    check(elementary["complete"]==1&&elementary["component_count"]==4&&
          elementary["decomposition_method"]=="monic_laurent_abelian_torsion"&&
          elementary["laurent_smith_invariants"]==json({1,2,2})&&
          elementary["radical_components"]["entries"]==elementary["entries"],
          "The two independent signs must give four rational prime contractions.");

    const auto cubic=solve({"x^3-t^4","y^3-t^4","z^3-t^4"},{"x","y","z","t"});
    check(cubic["complete"]==1&&cubic["component_count"]==5&&
          cubic["decomposition_method"]=="monic_laurent_abelian_torsion"&&
          cubic["laurent_smith_invariants"]==json({1,3,3})&&cubic["laurent_torsion_order"]==9&&
          cubic["laurent_torsion_exponent"]==3,
          "Nine cubic characters must give five rational Galois orbits.");
    std::vector<unsigned> orbitSizes;
    for(const auto& orbit:cubic["laurent_character_orbits"])
        orbitSizes.push_back(orbit["orbit_size"].get<unsigned>());
    std::ranges::sort(orbitSizes);
    check(orbitSizes==std::vector<unsigned>({1,2,2,2,2}),
          "The rational character degrees do not partition the cubic torsion group.");

    const auto unequal=solve({"x^4-t^5","y^2-t^5","z^4-t^5"},{"x","y","z","t"});
    check(unequal["complete"]==1&&unequal["component_count"]==6&&
          unequal["decomposition_method"]=="monic_laurent_abelian_torsion"&&
          unequal["laurent_smith_invariants"]==json({1,2,4}),
          "The mixed-order torsion group must separate rational and quadratic character fields.");

    const auto large=solve({"x^9-t^10","y^9-t^10","z^9-t^10"},{"x","y","z","t"});
    check(large["complete"]==0&&!large["unresolved_ideal"].empty(),
          "An out-of-budget Laurent decomposition must retain an unresolved ideal.");
}

void testSeparatedMonicPrimary() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](json entries,json variables) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",std::move(variables)},
            {"max_trials",2},{"max_projections",2}},"ideal_decompose").value();
    };
    const auto finite=solve({"x^5-2","y^7-3"},{"x","y"});
    check(finite["complete"]==1&&finite["component_count"]==1&&
          finite["decomposition_method"]=="separated_monic_coprime_fields"&&
          finite["separated_monic_fibre_dimension"]==35&&
          finite["separated_monic_components"][0]["residue_degree"]==35,
          "The degree-35 finite quotient must be certified by coprime Eisenstein degrees.");

    const auto repeated=solve({"(x^2+t*x+t)^2*(x^3+t*x+t)","y^5+t*y+t"},{"x","y","t"});
    check(repeated["complete"]==1&&repeated["component_count"]==2&&
          repeated["decomposition_method"]=="separated_monic_coprime_fields"&&
          repeated["separated_monic_fibre_dimension"]==35&&
          repeated["radical_components"]["entries"]!=repeated["entries"],
          "Independent monic factors must preserve the primary power and prime radical separately.");
    std::vector<unsigned> residueDegrees;
    for(const auto& component:repeated["separated_monic_components"])
        residueDegrees.push_back(component["residue_degree"].get<unsigned>());
    std::ranges::sort(residueDegrees);
    check(residueDegrees==std::vector<unsigned>({10,15}),"Coprime residue degrees changed the generic component size.");

    const auto overlapping=solve({"x^6+t*x+t","y^6+t*y+t"},{"x","y","t"});
    check(overlapping["decomposition_method"]!="separated_monic_coprime_fields",
          "The separated certificate cannot assume several algebraic extensions of degree six are disjoint.");
#endif
}

void testReducedGenericPrimaryDecomposition() {
#ifdef PENTA_HAVE_FLINT
    ScalarContext context;
    const auto report=executePolynomials(context,
        {{"entries",{"(x^2-t)^3","(y^2-t)^3"}},{"variables",{"x","y","t"}},
         {"generic_first",1},{"max_fibre_dimension",32},{"max_projections",1},{"max_trials",4}},
        "ideal_decompose").value();
    check(report["complete"]==1&&report["component_count"]==2&&
          report["verification"]=="exact_primary_intersection_checked"&&
          report["generic_certificate"]=="square_free_elimination_and_saturation"&&
          report["generic_dimension"]==36&&report["generic_radical_dimension"]==4&&
          report["generic_coordinate_annihilators"].size()==2&&
          report["generic_component_dimensions"]==json({18,18})&&
          report["generic_component_lengths"]==json({9,9})&&
          report["generic_residue_degrees"]==json({2,2})&&
          report["radical_components"]["entries"]!=report["entries"],
          "Reduced generic decomposition must retain both length-nine primary thickenings.");

    ScalarContext mixedContext;
    const auto mixed=executePolynomials(mixedContext,
        {{"entries",{"(x^2-t)^4","y^13","(x^2-t)*y^2"}},{"variables",{"x","y","t"}},
         {"generic_first",1},{"max_fibre_dimension",32},{"max_projections",1}},
        "ideal_decompose").value();
    check(mixed["complete"]==1&&mixed["component_count"]==1&&
          mixed["generic_certificate"]=="square_free_elimination_and_saturation"&&
          mixed["generic_dimension"]==38&&mixed["generic_radical_dimension"]==2&&
          mixed["generic_component_lengths"]==json({19}),
          "Mixed leading monomials must subtract their slices from the primary quotient dimension.");

    ScalarContext reorderedContext;
    const auto reordered=executePolynomials(reorderedContext,
        {{"entries",{"(x-y)^2","(y-t)^17"}},{"variables",{"x","y","t"}},
         {"generic_first",1},{"max_fibre_dimension",32},{"max_projections",1}},
        "ideal_decompose").value();
    check(reordered["complete"]==1&&reordered["component_count"]==1&&
          reordered["generic_certificate"]=="square_free_elimination_and_saturation"&&
          reordered["generic_dimension"]==34&&reordered["generic_radical_dimension"]==1,
          "Reordered lex elimination must find the coupled x annihilator.");

    ScalarContext limitedContext;
    const auto limited=executePolynomials(limitedContext,
        {{"entries",{"(x^2-t)^3","(y^2-t)^3"}},{"variables",{"x","y","t"}},
         {"generic_first",1},{"max_fibre_dimension",2},{"max_projections",1}},
        "ideal_decompose").value();
    check(limited["complete"]==0&&limited["outcome"]=="positive_dimensional_unresolved",
          "A reduced quotient beyond its declared budget must remain unresolved.");
#endif
}

void testGenericCoordinateFactorSplit() {
#ifdef PENTA_HAVE_FLINT
    const json variables={"x","y","t"};
    const json equations={"x^3-(t^2+1)",
        "(y^3-(t^2+1))*(y^3-2*(t^2+1))*(y^3-3*(t^2+1))*(y^3-4*(t^2+1))*(y^3-5*(t^2+1))"};
    ScalarContext context;
    const auto result=executePolynomials(context,{{"variables",variables},{"entries",equations},
        {"generic_first",1},{"max_fibre_dimension",16},{"max_projections",1}},"ideal_decompose").value();
    check(result.at("complete")==1&&result.at("component_count")==6&&
          result.at("decomposition_method")=="generic_coordinate_factor_split"&&
          result.at("generic_certificate")=="coordinate_elimination_factor_split"&&
          result.at("generic_dimension")==45&&result.at("generic_split_coordinate")=="y"&&
          result.at("closed_power")==1,
          "The exact coordinate split missed primary components of an oversized reduced generic fibre.");
    for(const auto* key:{"open_evidence","closed_evidence"})
        check(result.at(key).is_object(),"The checked split must retain complementary proof branches.");
#endif
}

void testSparseFinitePrimaryDecomposition() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](json entries) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",std::move(entries)},{"variables",{"x","y"}}},
                                  "ideal_decompose").value();
    };
    const auto repeated=solve({"(x^2-2)^4","(y^2-2)^4"});
    check(repeated.at("complete")==1&&repeated.at("component_count")==2&&
          repeated.at("decomposition_method")=="sparse_radical_projector_lift"&&
          repeated.at("quotient_dimension")==64&&repeated.at("radical_dimension")==4&&
          repeated.at("residue_degrees")==json::array({2,2})&&
          repeated.at("component_dimensions")==json::array({32,32})&&
          repeated.at("component_lengths")==json::array({16,16}),
          "The sparse finite lift lost overlapping quadratic residue fields or transverse nilpotents.");
    check(std::ranges::all_of(repeated.at("projector_lift"),[](const auto& item) {
        return item.at("newton_steps")>0;
    }),"The test did not exercise nontrivial idempotent lifting.");
    const auto& projectors=repeated.at("projectors");
    const auto a=projectors.at(0).get<std::string>(),b=projectors.at(1).get<std::string>();
    for(const auto& identity:{"("+a+")^2-("+a+")","("+a+")*("+b+")","("+a+")+("+b+")-1"}) {
        ScalarContext context;
        const auto reduced=run(context,"ideal_reduce",json::array({identity}),{"x","y"},
            {{"rhs",{"(x^2-2)^4","(y^2-2)^4"}}});
        check(reduced.at("member")==true,"A returned projector did not satisfy its identity modulo the input ideal.");
    }

    // The mixed leading monomial removes a 2-by-2 box of standards.
    const auto mixed=solve({"(x^2-2)^4","(y^2-2)^4","(x^2-2)^3*(y^2-2)^3"});
    check(mixed.at("complete")==1&&mixed.at("quotient_dimension")==60&&
          mixed.at("component_dimensions")==json::array({30,30}),
          "Sparse leading-monomial counting lost a coupled mixed relation.");
#endif
}

void testGeneralPrimaryDecomposition() {
    const auto split=[](ScalarContext& c,json entries,json coordinates,std::size_t trials=16) {
        return executePolynomials(c,{{"entries",entries},{"variables",coordinates},{"max_trials",trials}},
                                  "ideal_decompose").value();
    };
    ScalarContext c;
    const auto monomial=split(c,{"x^2*y","x*y^2","x^2*y+x*y^2"},{"x","y","z"});
    check(monomial["complete"]==1&&monomial["decomposition_method"]=="monomial_intersection"&&
          monomial["component_count"]==3&&monomial["rows"]==4&&monomial["intersection_generators"].size()==2,
          "A positive-dimensional monomial ideal lost an embedded pure-power component.");
    const auto unit=split(c,{"x","x-1"},{"x"});
    check(unit["complete"]==1&&unit["outcome"]=="unit_ideal"&&unit["component_count"]==0&&
          unit["unit_certificate"].size()==2,"An exact unit ideal lost its empty intersection certificate.");
    const auto zero=split(c,{"0","0"},{"x","y"});
    check(zero["complete"]==1&&zero["outcome"]=="zero_ideal"&&zero["component_count"]==1,
          "The zero ideal lost its prime component.");
    const auto positive=split(c,{"x^2+y^2","y^2+z^2"},{"x","y","z"});
#ifdef PENTA_HAVE_FLINT
    check(positive["complete"]==1&&positive["component_count"]==2&&
          positive["decomposition_method"]=="generic_fibre_primary_decomposition"&&
          positive["generic_dimension"]==4&&positive["generic_radical_dimension"]==4,
          "The generic fibre did not resolve the two prime algebraic covers.");
    const auto higher=split(c,{"x^5-z^5-1","y^5-z^5-2"},{"x","y","z"});
    check(higher["complete"]==0&&higher["outcome"]=="positive_dimensional_unresolved"&&
          higher["component_count"]==0,"The generic-fibre dimension allowance was ignored.");
    const auto generic=[](ScalarContext& context,json entries,json coordinates) {
        return executePolynomials(context,{{"entries",entries},{"variables",coordinates},{"max_trials",8},{"generic_first",1}},
                                  "ideal_decompose").value();
    };
    const auto thickGeneric=generic(c,{"(x^2+y^2)^2","(y^2+z^2)^2"},{"x","y","z"});
    check(thickGeneric["complete"]==1&&thickGeneric["component_count"]==2&&
          thickGeneric["generic_dimension"]==16&&thickGeneric["generic_radical_dimension"]==4&&
          thickGeneric["generic_factor_exponents"]==json::array({3,3}),
          "The generic trace kernel lost noncyclic primary structure.");
    const json coordinates={"x","y","z","u","v"};
    const json wideGenerators={"x^2-y^3","(y^5-z-u*v)^2*(y^5-z-u*v-1)"};
    const auto decomposeFibre=[&](const json& entries,int dimensionLimit,int projections=1,int trials=2) {
        return executePolynomials(c,{{"entries",entries},{"variables",coordinates},{"max_trials",trials},
            {"generic_first",1},{"max_fibre_dimension",dimensionLimit},{"max_projections",projections}},
            "ideal_decompose").value();
    };
    const auto bounded=decomposeFibre(wideGenerators,16);
    check(bounded["complete"]==0&&bounded["component_count"]==0&&bounded["max_fibre_dimension"]==16,
          "A quotient beyond the configured dimension was incorrectly certified.");
    const auto wide=decomposeFibre(wideGenerators,32);
    check(wide["complete"]==1&&wide["component_count"]==2&&wide["generic_dimension"]==30&&
          wide["generic_radical_dimension"]==20&&wide["generic_certificate"]=="cyclic_krylov_basis"&&
          wide["generic_residue_degrees"]==json::array({10,10})&&
          (wide["generic_factor_exponents"]==json::array({1,2})||wide["generic_factor_exponents"]==json::array({2,1}))&&
          wide["generic_parameter_coordinates"]==json::array({"z","u","v"})&&wide["closed_power"]==0,
          "The 30-dimensional cyclic generic fibre lost its primary powers or its base.");
    const auto sameIdeal=[&](const json& first,const json& second) {
        const auto contained=[&](const json& lhs,const json& rhs) {
            return std::ranges::all_of(lhs,[&](const auto& polynomial) {
                return run(c,"ideal_reduce",json::array({polynomial}),coordinates,{{"rhs",rhs}})["member"]==true;
            });
        };
        return contained(first,second)&&contained(second,first);
    };
    check(wide["verification"]=="exact_primary_intersection_checked"&&sameIdeal(wide["open_ideal"],wideGenerators),
          "The expanded generic intersection does not match the original ideal.");
    const auto checkBranch=[&](const json& report,bool radical) {
        std::array<json,2> components={json::array(),json::array()};
        const auto& entries=report.at("entries");
        for(std::size_t row=0;row<entries.size();row+=2)
            components.at(static_cast<std::size_t>(std::stoi(stringAt(entries[row]))-1)).push_back(entries[row+1]);
        const json first={"x^2-y^3",radical?"y^5-z-u*v":"(y^5-z-u*v)^2"};
        const json second={"x^2-y^3","y^5-z-u*v-1"};
        return (sameIdeal(components[0],first)&&sameIdeal(components[1],second))||
               (sameIdeal(components[1],first)&&sameIdeal(components[0],second));
    };
    check(checkBranch(wide,false)&&checkBranch(wide["radical_components"],true),
          "The cyclic fibre failed to recover the individual primary and prime ideals.");
    const json noncyclicGenerators={"(x^2-z-u*v)^2*(x^2-z-u*v-1)","y^5"};
    const auto truncated=decomposeFibre(noncyclicGenerators,16);
    check(truncated["complete"]==0&&truncated["component_count"]==0,
          "The sparse radical search ignored the configured dimension limit.");
    const auto noncyclic=decomposeFibre(noncyclicGenerators,32);
    check(noncyclic["complete"]==1&&noncyclic["verification"]=="exact_primary_intersection_checked"&&
          noncyclic["component_count"]==2&&noncyclic["generic_certificate"]=="sparse_coordinate_radical"&&
          noncyclic["generic_dimension"]==30&&noncyclic["generic_radical_dimension"]==4&&
          noncyclic["generic_nilradical_generators"].size()==2&&noncyclic["generic_residue_degrees"]==json::array({2,2}),
          "The sparse coordinate radical did not verify the two residue fields and transverse nilpotents.");
    check(sameIdeal(noncyclic["open_ideal"],noncyclicGenerators),
          "The sparse generic intersection does not recover the complete input ideal.");
    const auto& factors=noncyclic.at("generic_factor_exponents");
    for(std::size_t index=0;index<2;++index) {
        const auto multiplicity=factors.at(index).get<unsigned>();
        const bool doubled=multiplicity==2;
        check(multiplicity==1||doubled,"A sparse generic component lost its multiplicity.");
        check(noncyclic.at("generic_component_dimensions").at(index)==(doubled?20:10)&&
              noncyclic.at("generic_component_lengths").at(index)==(doubled?10:5),
              "A sparse primary component lost its full transverse length.");
        const auto select=[&](const json& report) {
            auto component=json::array();
            const auto& entries=report.at("entries");
            for(std::size_t row=0;row<entries.size();row+=2)
                if(entries[row]==std::to_string(index+1))component.push_back(entries[row+1]);
            return component;
        };
        const auto primary=select(noncyclic);
        const auto prime=select(noncyclic["radical_components"]);
        check(sameIdeal(primary,{doubled?"(x^2-z-u*v)^2":"x^2-z-u*v-1","y^5"})&&
              sameIdeal(prime,{doubled?"x^2-z-u*v":"x^2-z-u*v-1","y"}),
              "The sparse radical and primary ideals do not match their independent references.");
    }
    check(factors.at(0)!=factors.at(1),"The two sparse components must have distinct multiplicities.");
    const auto collapsed=decomposeFibre({"(x^2-z-u*v)^2","(y^3-z-u*v)^2"},32,1,1);
    check(collapsed["complete"]==0&&collapsed["component_count"]==0,
          "A short relation that misses a reduced coordinate was incorrectly certified.");
    rejects([&]{(void)decomposeFibre(wideGenerators,33);},1);
    rejects([&]{(void)decomposeFibre(wideGenerators,32,0);},1);

    const auto exceptional=generic(c,{"x^2-z^2-1","z^2*(y^2-z^2-2)"},{"x","y","z"});
    check(exceptional["complete"]==1&&exceptional["component_count"]==3&&
          exceptional["decomposition_method"]=="generic_fibre_primary_decomposition"&&
          exceptional["generic_parameter_coordinates"]==json::array({"z"})&&
          exceptional["closed_power"]==1&&exceptional.contains("closed_ideal"),
          "The generic contraction lost the exceptional doubled fibre.");
    const auto mixed=split(c,{"x*(x*y-z^2)","y*(x*y-z^2)"},{"x","y","z"});
    check(mixed["complete"]==1&&mixed["component_count"]==2&&
          mixed["decomposition_method"]=="factor_saturation_split"&&mixed["closed_power"]==1,
          "The exact saturation split lost a component of the cone and line.");
    const auto thickened=split(c,{"x*(x*y-z^2)^2","y*(x*y-z^2)^2"},{"x","y","z"});
    check(thickened["complete"]==1&&thickened["component_count"]==2&&
          thickened["decomposition_method"]=="factor_saturation_split"&&thickened["closed_power"]==2,
          "The saturation split discarded the thickened cone's primary power.");
    const auto twisted=split(c,{"x*z-y^2","x*w-y*z","y*w-z^2"},{"x","y","z","w"});
    check(twisted["complete"]==1&&twisted["component_count"]==1&&
          twisted["decomposition_method"]=="localized_linear_chart"&&twisted["closed_power"]==0&&
          twisted["open_evidence"]["elimination_ideal"].size()==1,
          "The twisted cubic cone failed its exact graph contraction or prime lifting.");
    const auto cylinder=split(c,{"(x^2-2)^2","(y^2-2)^2"},{"x","y","z"});
    check(cylinder["complete"]==1&&cylinder["component_count"]==2&&
          cylinder["decomposition_method"]=="polynomial_extension"&&
          cylinder["component_lengths"]==json::array({4,4}),
          "Extending over a free variable lost primary multiplicities from a finite base.");
    const auto finite=split(c,{"(x^2-2)^2","(y^2-2)^2"},{"x","y"});
    check(finite["complete"]==1&&finite["component_count"]==2&&finite["quotient_dimension"]==16&&
          finite["radical_dimension"]==4&&finite["decomposition_method"]=="artinian_crt"&&
          finite["component_lengths"]==json::array({4,4})&&finite["residue_degrees"]==json::array({2,2})&&
          finite["factor_exponents"]==json::array({3,3})&&finite["trials"]==4,
          "The exact CRT decomposition lost transverse nilpotence or algebraic conjugate points.");
    check(finite["projectors"].size()==2&&finite["annihilator_certificate"].size()==2&&
          finite["radical_components"]["rows"].get<std::size_t>()>finite["rows"].get<std::size_t>(),
          "The finite primary intersection lacks its projector or radical certificates.");
    const auto limited=split(c,{"x^2-2","y^2-2"},{"x","y"},2);
    check(limited["complete"]==0&&limited["outcome"]=="separating_form_limit"&&limited["trials"]==2,
          "A projection with colliding geometric points was incorrectly certified.");
    const auto triangular=split(c,{"x-y^2","(y-z)^2*(y+1)"},{"x","y","z"});
    check(triangular["complete"]==1&&triangular["component_count"]==2&&
          triangular["decomposition_method"]=="triangular_coordinate_substitution"&&
          triangular["contracted_decomposition_method"]=="principal_factorization"&&
          triangular["coordinate_relations"].size()==1&&triangular["rows"]==4,
          "The exact substitution did not lift positive-dimensional primary components.");
#else
    check(positive["complete"]==0&&positive["outcome"]=="positive_dimensional_unresolved"&&
          positive["component_count"]==0,"An unresolved positive-dimensional ideal was certified.");
#endif
    ScalarContext guarded;
    guarded.condition("nonzero",guarded.variable("x"));
    rejects([&]{(void)split(guarded,{"x","x-1"},{"x"});},1);
    rejects([&]{(void)split(c,{"x","x-1"},{"x"},65);},1);
}

void testIdealSyzygies() {
    const auto solve=[](const json& entries) {
        ScalarContext context;
        return executePolynomials(context,{{"entries",entries},{"variables",{"x","y"}}},"ideal_syzygies").value();
    };
    ScalarContext context;
    const auto equivalent=[&](const json& current,const char* expected) {
        return context.zero(context.sub(context.parse(current.get<std::string>()),context.parse(expected)))=="proved";
    };
    const auto report=solve({"x^2","x*y","y^2"});
    check(report["critical_pairs_verified"]==3&&report["generator_count"]>=2,"Not all syzygy pairs were verified.");
    const auto& entries=report["entries"];
    bool first=false,second=false;
    for(std::size_t i=0;i<entries.size();i+=3) {
        first|=equivalent(entries[i],"y")&&equivalent(entries[i+1],"-x")&&equivalent(entries[i+2],"0");
        second|=equivalent(entries[i],"0")&&equivalent(entries[i+1],"y")&&equivalent(entries[i+2],"-x");
    }
    check(first&&second,"The known syzygy generators of the square of the maximal ideal were lost.");

    const auto redundant=solve({"0","x","2*x"});
    check(redundant["generator_count"]==2&&equivalent(redundant["entries"][0],"1")&&
          equivalent(redundant["entries"][4],"1")&&equivalent(redundant["entries"][5],"-1/2"),
          "Zero and redundant original generators were lost in the presentation.");
    const auto noSyzygies=solve({"x"});
    check(noSyzygies["rows"]==0&&noSyzygies["columns"]==1,
          "A nonzero principal generator acquired a false relation.");
    const auto zero=solve({"0","0"});
    check(zero["rows"]==2&&zero["entries"]==json({"1","0","0","1"}),
          "Zero generators must have the free coefficient relations.");
}

void testAutomaticNewtonBranches() {
#ifdef PENTA_HAVE_FLINT
    ScalarContext context;
    const auto recovered=run(context,"ramified_series",{"(y-x)^2-2*x^3*(1+x)"},{"x","y"},
                             {{"auto_refine",1},{"generator","g"},{"leading","1"},{"branch",2},{"terms",5}});
    check(recovered.at("branch_count")==2&&recovered.at("unresolved_count")==0&&
          recovered.at("valuation")==2&&recovered.at("ramification")==2&&recovered.at("field_degree")==2,
          "Automatic Newton descent did not discover both algebraic terminal branches.");
    const auto& c=recovered.at("entries");
    check(c.size()==6&&equal(context,c[0],"1")&&equal(context,c[1],"g")&&equal(context,c[2],"0")&&
          equal(context,c[3],"g/2")&&equal(context,recovered.at("field_polynomial"),"g^2-2"),
          "The exact algebraic coefficients of the automatically refined branch are wrong.");
    const auto& bounds=recovered.at("field_isolator").at("entries");
    check(context.sign(context.sub(context.parse(stringAt(bounds[0])),context.parse("1")))==1&&
          context.sign(context.sub(context.parse("2"),context.parse(stringAt(bounds[1]))))==1,
          "The second branch did not select the positive isolated algebraic root.");

    const auto exact=run(context,"ramified_series",{"(y-x)^2"},{"x","y"},
                         {{"auto_refine",1},{"generator","g"},{"leading","1"}});
    check(exact.at("exact_branch")==1&&exact.at("branch_count")==1&&exact.at("entries")==json({"1"}),
          "Automatic Newton descent failed to retain a repeated exact branch.");
    const auto zero=run(context,"ramified_series",{"y^2-x*y"},{"x","y"},
                        {{"auto_refine",1},{"generator","g"}});
    check(zero.at("exact_branch")==1&&zero.at("branch_count")==2&&zero.at("entries")==json({"0"}),
          "The identically-zero branch was lost.");
    const auto limited=run(context,"ramified_series",{"(y-x)^2-x^3"},{"x","y"},
                           {{"auto_refine",1},{"generator","g"},{"max_depth",0}});
    check(limited.at("outcome")=="branch_unresolved"&&limited.at("unresolved_count")==1&&
          !limited.contains("entries"),"Depth exhaustion reported a certified branch.");
#endif
}

void testAlgebraicNewtonRefinement() {
#ifdef PENTA_HAVE_FLINT
    const auto solve=[](const char* polynomial,int branch,int depth) {
        ScalarContext context;
        return run(context,"ramified_series",{polynomial},{"x","y"},
            {{"auto_refine",1},{"generator","g"},{"terms",4},{"branch",branch},{"max_depth",depth}});
    };
    const auto blocked=solve("(y^2-2)^2-8*x^2",1,0);
    check(blocked.at("outcome")=="branch_unresolved"&&blocked.at("unresolved_count")==2,
          "A depth-zero search incorrectly claimed to resolve repeated algebraic roots.");
    for(int branch=1;branch<=4;++branch) {
        ScalarContext context;
        const auto rational=solve("(y^2-2)^2-8*x^2",branch,3);
        check(rational.at("outcome")=="verified"&&rational.at("branch_count")==4&&
              rational.at("unresolved_count")==0&&rational.at("field_degree")==2&&
              equal(context,rational.at("entries").at(0),"g")&&equal(context,rational.at("entries").at(2),"-g/4"),
              "A rational correction past a repeated algebraic root did not retain the field-valued prefix and suffix.");
        const auto algebraic=solve("(y^2-2)^2-16*x^2",branch,3);
        const auto& characters=algebraic.at("entries");
        check(algebraic.at("outcome")=="verified"&&algebraic.at("branch_count")==4&&algebraic.at("unresolved_count")==0&&
              (equal(context,characters.at(1),"g")||equal(context,characters.at(1),"-g"))&&
              equal(context,characters.at(2),"-g/2"),
              "The native field norm did not recover a nonrational correction in the current number field.");
    }
    const auto extension=solve("(y^2-2)^2-24*x^2",1,3);
    check(extension.at("outcome")=="branch_unresolved"&&extension.at("unresolved_count")==4,
          "A necessary field extension was silently treated as a supported branch.");
#endif
}

void testSeriesRecurrences() {
    ScalarContext context;
    const auto same=[&](const json& actual,const char* expected) {
        return context.zero(context.sub(context.parse(actual.get<std::string>()),context.parse(expected)))=="proved";
    };
    json fit={{"entries",{"1","1","1/2","1/6","1/24","1/120","1/720","1/5040"}},
        {"variables",{"n"}},{"max_order",2},{"max_degree",2},{"holdout",2}};
    const auto good=executePolynomials(context,fit,"reconstruct_recurrence").value();
    check(good["outcome"]=="candidate_verified_on_samples"&&good["holdout_equations_checked"]==2&&
        good["coverage"]=="finite_supplied_series_only"&&same(good["entries"][0],"-1")&&
        same(good["entries"][1],"n+1"),"Exact recurrence reconstruction failed the exponential coefficients.");
    fit["entries"][7]="1/5000";
    const auto bad=executePolynomials(context,fit,"reconstruct_recurrence").value();
    check(bad["outcome"]=="holdout_rejected"&&bad["first_failed_index"]==6&&!bad.contains("entries"),
          "The held-out recurrence test accepted a conflicting tail.");
    fit["entries"]={"0","0","0","0","0","0"};
    const auto zero=executePolynomials(context,fit,"reconstruct_recurrence").value();
    check(zero["outcome"]=="no_unique_candidate"&&!zero.contains("entries"),
          "All-zero data must not certify a unique recurrence.");
    fit["entries"][0]="n";
    rejects([&]{(void)executePolynomials(context,fit,"reconstruct_recurrence");},1);

    const auto lowered=executePolynomials(context,{{"entries",{"x+x^2","1+x"}},{"variables",{"x","n"}}},
        "operator_series_recurrence").value();
    check(lowered["equation_offset"]==2&&lowered["recurrence_order"]==3&&same(lowered["entries"][0],"1")&&
        same(lowered["entries"][1],"1")&&same(lowered["entries"][2],"n+2")&&same(lowered["entries"][3],"n+3"),
        "Exact operator lowering lost a shift or its derivative factor.");
    check(lowered["initial_constraints"]["rows"]==2&&lowered["initial_constraints"]["columns"]==3&&
        lowered["initial_constraints"]["entries"]==json({"0","1","0","1","1","2"}),
        "The lower-index operator equations were lost.");
    rejects([&]{(void)executePolynomials(context,{{"entries",{"n","1"}},{"variables",{"x","n"}}},
        "operator_series_recurrence");},1);
}

void testFuchsianMatrixMonodromy() {
    const auto evaluate=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"fuchsian_matrix_monodromy").value();
    };
    const json square={"-2","-2","2","-2","2","2","-2","2","-2","-2"};
    json request={{"entries",square},{"vertex_count",5},{"matrix_order",3},
        {"poles",{"0","0","1","0"}},
        {"residues",{"0","1","0","0","0","1","0","0","0","0","0","1","0","0","0","0","0","0"}}};
    const auto forward=evaluate(request);
    ScalarContext proof;
    check(forward["outcome"]=="certified"&&forward["nilpotence_index"]==3&&forward["rows"]==3&&
          equal(proof,forward["entries"].at(2),"-2*pi^2")&&
          equal(proof,forward["imaginary_value"]["entries"].at(1),"2*pi")&&
          equal(proof,forward["imaginary_value"]["entries"].at(2),"2*pi"),
          "The certified nilpotent matrix exponential lost the quadratic real term or imaginary winding terms.");
    request["entries"]={"-2","-2","-2","2","2","2","2","-2","-2","-2"};
    const auto backward=evaluate(request);
    check(backward["outcome"]=="certified"&&equal(proof,backward["entries"].at(2),"-2*pi^2")&&
          equal(proof,backward["imaginary_value"]["entries"].at(2),"-2*pi"),
          "Reversed input loop did not invert the certified matrix exponential.");
    request["residues"]={"0","1","0","0","0","0","0","0","0","0","0","0","1","0","0","0","0","0"};
    const auto noncommuting=evaluate(request);
    check(noncommuting["outcome"]=="noncommuting_residues"&&!noncommuting.contains("entries"),
          "A commutation obstruction must prevent a scalarized matrix exponential.");
    request["residues"]={"1","0","0","0","1","0","0","0","1","1","0","0","0","1","0","0","0","1"};
    const auto nonnilpotent=evaluate(request);
    check(nonnilpotent["outcome"]=="nonnilpotent_weighted_sum"&&!nonnilpotent.contains("imaginary_value"),
          "A nonnilpotent sum was accepted as a terminating exact exponential.");
    request["poles"]={"0","0","-2","0"};
    const auto contact=evaluate(request);
    check(contact["outcome"]=="pole_on_path"&&contact["bad_pole"]==2&&contact["bad_edge"]==1&&
          !contact.contains("entries"),"Matrix monodromy must retain the exact pole-on-path rejection.");
}

void testFuchsianMonodromy() {
    ScalarContext c;
    constexpr auto action="fuchsian_monodromy";
    const json ccw={"-2","0","0","-2","2","0","0","2","-2","0"};
    const json cw={"-2","0","0","2","2","0","0","-2","-2","0"};
    const json poles={"0","0","1/3","3","0","1/2","1","0","-1/4"};
    const auto forward=run(c,action,ccw,{"x"},{{"poles",poles},{"vertex_count",5}});
    check(forward["verification"]=="exact_monodromy_verified"&&equal(c,forward["entries"].at(0),"1/12")&&
          equal(c,forward["multiplier_order"],"12")&&equal(c,forward["total_turns"],"1/12"),
          "The exact residue sum must combine only the windings of enclosed poles.");
    const auto& windings=forward["winding_numbers"]["entries"];
    check(equal(c,windings.at(0),"1")&&equal(c,windings.at(1),"0")&&equal(c,windings.at(2),"1"),
          "Winding results must retain the supplied pole order.");
    const auto backward=run(c,action,cw,{"x"},{{"poles",poles},{"vertex_count",5}});
    check(equal(c,backward["entries"].at(0),"11/12")&&equal(c,backward["total_turns"],"-1/12"),
          "Path reversal must reverse additive turns and conjugate the multiplier.");

    auto repeated=ccw;
    for(std::size_t i=2;i<ccw.size();++i)repeated.push_back(ccw.at(i));
    const auto twice=run(c,action,repeated,{"x"},
        {{"poles",{"1/2","-1/4","5/6"}},{"vertex_count",9}});
    check(equal(c,twice["winding_numbers"]["entries"].at(0),"2")&&
          equal(c,twice["total_turns"],"5/3")&&equal(c,twice["entries"].at(0),"2/3")&&
          equal(c,twice["multiplier_order"],"3"),"Repeated loops must return the reduced cyclotomic phase.");
    const auto retraced=run(c,action,{"1","0","2","0","3","0","1","0"},{"x"},
        {{"poles",{"0","0","1/4"}},{"vertex_count",4}});
    check(equal(c,retraced["total_turns"],"0")&&equal(c,retraced["multiplier_order"],"1"),
          "A retraced path on the counting ray must have trivial monodromy.");

    const auto hit=[&](const json& singularity) {
        return executePolynomials(c,{{"entries",ccw},{"poles",singularity},{"vertex_count",5}},action).value();
    };
    const auto edge=hit({"-1","-1","1/2"});
    const auto vertex=hit({"0","-2","1/2"});
    check(edge["outcome"]=="pole_on_path"&&edge["bad_pole"]==1&&edge["bad_edge"]==1&&
          !edge.contains("entries")&&vertex["outcome"]=="pole_on_path",
          "A pole on an edge or vertex must prevent certification.");
    bool openRejected=false,duplicateRejected=false;
    try {(void)run(c,action,{"0","0","1","0","1","1","0","1"},{"x"},
                   {{"poles",poles},{"vertex_count",4}});}
    catch(const Error& error){openRejected=error.status==1;}
    try {(void)run(c,action,ccw,{"x"},{{"poles",{"0","0","1/2","0","0","-1/2"}},{"vertex_count",5}});}
    catch(const Error& error){duplicateRejected=error.status==1;}
    check(openRejected&&duplicateRejected,"Open paths and ambiguous duplicate poles must be rejected.");
}

void testFormalAdjoints() {
    const auto adjoint=[](const json& coefficients) {
        ScalarContext c;
        return executePolynomials(c,{{"variables",{"x"}},{"entries",coefficients}},"operator_adjoint").value();
    };
    const auto skew=adjoint({"0","x"});
    ScalarContext c;
    const auto same=[&](const json& actual,const char* expected) {
        return c.zero(c.sub(c.parse(actual.get<std::string>()),c.parse(expected)))=="proved";
    };
    check(skew["self_adjoint"]==0&&same(skew["entries"][0],"-1")&&same(skew["entries"][1],"-x"),
          "The order-one adjoint lost the derivative of its coefficient.");
    const auto doubly=adjoint(skew.at("entries"));
    check(same(doubly["entries"][0],"0")&&same(doubly["entries"][1],"x"),"Double formal adjunction changed the operator.");
    const auto legendre=adjoint({"6","-2*x","1-x^2"});
    check(legendre["self_adjoint"]==1&&legendre["result_order"]==2,
          "The Legendre operator in divergence form must be self-adjoint.");
    const auto nonlinear=adjoint({"0","0","0","x^4"});
    check(same(nonlinear["entries"][0],"-24*x")&&same(nonlinear["entries"][1],"-36*x^2")&&
          same(nonlinear["entries"][2],"-12*x^3")&&same(nonlinear["entries"][3],"-x^4"),
          "The third-order adjoint lost binomial weights.");
}

void testNoetherJets() {
    constexpr auto action="variational_jets";
    json request={{"variables",{"q","v","a","t"}},{"entries",{"v^2/2"}},
                  {"jet_rows",1},{"jet_columns",3},{"has_time",true},{"generator",{"t"}},{"boundary","q"}};
    ScalarContext c;
    const auto boost=executePolynomials(c,request,action).value();
    check(boost["noether_verified"]==1&&boost["noether_status"]=="proved"&&boost["noether_defect"]=="0"&&
          c.zero(c.sub(c.parse(boost["noether_charge"].get<std::string>()),c.parse("t*v-q")))=="proved",
          "The Galilean charge failed the exact boundary Noether identity.");
    request.erase("boundary");
    const auto falseBoost=executePolynomials(c,request,action).value();
    check(falseBoost["noether_status"]=="disproved"&&falseBoost["noether_verified"]==0&&
          !falseBoost.contains("noether_charge")&&falseBoost["noether_defect"]=="v",
          "A nonzero Noether defect was returned as a conservation law.");
    request["generator"]={"v"};
    rejects([&]{(void)executePolynomials(c,request,action);},1);

    const auto higher=executePolynomials(c,{{"variables",{"q","v","a","j","b"}},
        {"entries",{"(a^2-v^2)/2"}},{"jet_rows",1},{"jet_columns",5},{"generator",{"1"}}},action).value();
    check(higher["noether_verified"]==1&&c.zero(c.sub(c.parse(higher["noether_charge"].get<std::string>()),
          c.parse("-v-j")))=="proved","The second-order Noether charge lost its higher-derivative momentum.");
}

void testHolonomicVariations() {
    constexpr auto action="variational_jets";
    const auto analyze=[&](const json& request) {
        ScalarContext scope;
        return executePolynomials(scope,request,action).value();
    };
    ScalarContext proof;
    const auto circleRequest=json{{"variables",{"x","u","a","y","v","b"}},{"entries",{"(u^2+v^2)/2"}},
        {"jet_rows",2},{"jet_columns",3},{"constraints",{"x^2+y^2-1"}},{"generator",{"-y","x"}}};
    const auto circle=analyze(circleRequest);
    const auto& matrix=circle.at("matrices");
    const auto& acceleration=matrix.at("constraint_acceleration_numerators").at("entries");
    check(circle.at("constraint_verified")==1&&circle.at("constraint_status")=="regular_chart_verified"&&
          equal(proof,circle.at("constraint_determinant"),"4*(x^2+y^2)")&&
          equal(proof,acceleration.at(0),"-4*x*(u^2+v^2)")&&
          equal(proof,acceleration.at(1),"-4*y*(u^2+v^2)")&&
          equal(proof,matrix.at("constraint_multiplier_numerators").at("entries").at(0),"-2*(u^2+v^2)"),
          "The circular guide must give exactly its independently derived radial reaction.");
    check(equal(proof,matrix.at("constraint_tangent").at("entries").at(0),"2*x*u+2*y*v")&&
          circle.at("constraint_work_identity_residual")=="0"&&circle.at("constraint_energy_balance_residual")=="0"&&
          circle.at("constraint_time_power_numerator")=="0"&&circle.at("noether_constraint_tangency_verified")==1&&
          equal(proof,circle.at("noether_charge"),"x*v-y*u"),
          "The stationary guide must have the verified work balance and a tangent rotation charge.");

    const auto movingRequest=json{{"variables",{"q","v","a","t"}},{"entries",{"v^4/4+t*q"}},
        {"jet_rows",1},{"jet_columns",3},{"has_time",true},{"constraints",{"q-t^2"}}};
    const auto moving=analyze(movingRequest);
    const auto& movingMatrices=moving.at("matrices");
    check(moving.at("constraint_verified")==1&&equal(proof,moving.at("constraint_determinant"),"1")&&
          equal(proof,movingMatrices.at("constraint_acceleration_numerators").at("entries").at(0),"2")&&
          equal(proof,movingMatrices.at("constraint_multiplier_numerators").at("entries").at(0),"6*v^2-t")&&
          equal(proof,moving.at("constraint_time_power_numerator"),"2*t*(6*v^2-t)")&&
          equal(proof,moving.at("constrained_energy_rate_numerator"),"v*(6*v^2-t)-q")&&
          moving.at("constraint_energy_balance_residual")=="0",
          "A moving holonomic guide must include both constraint work and the explicit Lagrangian time derivative.");

    auto nonTangent=movingRequest;
    nonTangent["entries"]={"v^2/2"};
    nonTangent["generator"]={"1"};
    const auto noether=analyze(nonTangent);
    check(noether.at("noether_status")=="constraint_tangency_unresolved"&&noether.at("noether_verified")==0&&
          !noether.contains("noether_charge"),"A position translation cannot certify a charge across a constrained guide.");

    auto dependent=circleRequest;
    dependent.erase("generator");
    dependent["constraints"]={"x","2*x"};
    const auto singular=analyze(dependent);
    check(singular.at("constraint_status")=="singular_kkt"&&singular.at("constraint_verified")==0&&
          !singular.at("matrices").contains("constraint_multiplier_numerators"),
          "A dependent constraint block must preserve its unresolved singular chart.");

    auto invalid=circleRequest;
    invalid["constraints"]={"u"};
    rejects([&]{(void)analyze(invalid);},1);
    auto fourthOrder=json{{"variables",{"q","v","a","j","s","t"}},{"entries",{"(a^2+v^2)/2+t*q"}},
        {"jet_rows",1},{"jet_columns",5},{"has_time",true},{"constraints",{"q-t^4"}},
        {"constraint_anchor",{"1","4","12","24","1"}}};
    const auto fourth=analyze(fourthOrder);
    const auto& fourthMatrices=fourth.at("matrices");
    check(fourth.at("derivative_order")==2&&fourth.at("constraint_highest_order")==4&&
          fourth.at("constraint_anchor_verified")==1&&fourth.at("constraint_anchor_status")=="analytic_local_flow_verified"&&
          fourthMatrices.at("constraint_prolongations").at("columns")==5&&
          equal(proof,fourthMatrices.at("constraint_prolongations").at("entries").back(),"s-24")&&
          equal(proof,fourthMatrices.at("constraint_anchor_highest_jets").at("entries").front(),"24")&&
          equal(proof,fourthMatrices.at("constraint_anchor_multipliers").at("entries").front(),"-13")&&
          fourth.at("constraint_energy_balance_residual")=="0"&&fourth.at("constraint_work_identity_residual")=="0",
          "The fourth-order moving guide lost a signed highest-jet, contact or work certificate.");
    fourthOrder["constraint_anchor"]={"1","4","12","23","1"};
    const auto inconsistent=analyze(fourthOrder);
    check(inconsistent.at("constraint_verified")==1&&inconsistent.at("constraint_anchor_verified")==0&&
          inconsistent.at("constraint_anchor_status")=="lower_constraints_inconsistent"&&
          equal(proof,inconsistent.at("matrices").at("constraint_anchor_residuals").at("entries").back(),"-1"),
          "A consistent symbolic chart incorrectly accepted an incompatible third initial derivative.");
    fourthOrder["constraints"]={"q^2"};
    fourthOrder["constraint_anchor"]={"0","0","0","0","0"};
    const auto singularAnchor=analyze(fourthOrder);
    check(singularAnchor.at("constraint_anchor_status")=="singular_at_anchor"&&
          singularAnchor.at("constraint_anchor_verified")==0&&
          !singularAnchor.at("matrices").contains("constraint_anchor_highest_jets"),
          "A singular initial determinant was treated as a nonzero regular patch.");

    const auto sixth=analyze({{"variables",{"q","v","a","j","s","u","w","t"}},{"entries",{"j^2/2+t*q"}},
        {"jet_rows",1},{"jet_columns",7},{"has_time",true},{"constraints",{"q-t^6"}},
        {"constraint_anchor",{"1","6","30","120","360","720","1"}}});
    const auto& sixthMatrices=sixth.at("matrices");
    check(sixth.at("derivative_order")==3&&sixth.at("constraint_highest_order")==6&&
          sixth.at("constraint_anchor_verified")==1&&equal(proof,sixth.at("entries").front(),"t-w")&&
          equal(proof,sixthMatrices.at("constraint_anchor_highest_jets").at("entries").front(),"720")&&
          equal(proof,sixthMatrices.at("constraint_anchor_multipliers").at("entries").front(),"719")&&
          sixth.at("constraint_energy_balance_residual")=="0",
          "The sixth-order moving guide failed its exact highest derivative or multiplier.");
    auto preparedCircle=circleRequest;
    preparedCircle["constraint_anchor"]={"1","0","0","1"};
    const auto circularAnchor=analyze(preparedCircle);
    check(circularAnchor.at("constraint_anchor_verified")==1&&
          equal(proof,circularAnchor.at("matrices").at("constraint_anchor_highest_jets").at("entries").at(0),"-1"),
          "The lower-jet anchor ordering mixed coordinates in a coupled first-order action.");
}

void testVariationalJets() {
    const auto run=[](const char* input,const json& variables,std::size_t rows,std::size_t columns,bool hasTime) {
        ScalarContext context;
        return executePolynomials(context,{{"variables",variables},{"entries",{input}},
            {"jet_rows",rows},{"jet_columns",columns},{"has_time",hasTime}},"variational_jets").value();
    };
    ScalarContext expressions;
    const auto equivalent=[&](const json& value,const char* reference) {
        return expressions.zero(expressions.sub(expressions.parse(value.get<std::string>()),
            expressions.parse(reference)))=="proved";
    };
    const auto timed=run("(x2^2-x1^2)/2+t*x0",{"x0","x1","x2","x3","x4","t"},1,5,true);
    const auto& momenta=timed["matrices"]["momenta"]["entries"];
    check(timed["derivative_order"]==2&&timed["time_translation_invariant"]==0&&
          equivalent(timed["entries"][0],"t+x2+x4")&&equivalent(momenta[0],"-x1-x3")&&
          equivalent(momenta[1],"x2")&&equivalent(timed["energy"],"x2^2/2-x1^2/2-x1*x3-t*x0")&&
          equivalent(timed["energy_identity_residual"],"0")&&equivalent(timed["explicit_time_derivative"],"x0"),
          "Second-order variational jets failed the analytical variations or energy balance.");
    const auto coupled=run("(u^2+v^2-k*(x-y)^2)/2",{"x","u","ax","y","v","ay","k"},2,3,false);
    check(coupled["time_translation_invariant"]==1&&coupled["coordinate_count"]==2&&
          equivalent(coupled["entries"][0],"-ax-k*(x-y)")&&equivalent(coupled["entries"][1],"-ay+k*(x-y)")&&
          equivalent(coupled["energy"],"(u^2+v^2+k*(x-y)^2)/2"),
          "Coupled first-order variation did not preserve the time-translation integral.");
    bool refused=false;
    try {(void)run("ax^2",{"x","u","ax"},1,3,false);}
    catch(const Error& error){refused=error.status==1;}
    check(refused,"Lagrangians may not depend on jets declared only for the equations.");
}

void testRationalVariationalJets() {
#ifdef PENTA_HAVE_FLINT
    const auto compute=[](const json& request) {
        ScalarContext context;
        return executePolynomials(context,request,"variational_jets").value();
    };
    const auto identity=[](const json& actual,const char* expected,std::vector<std::string> variables,
                           std::string_view testAxis={}) {
        for(int value=0;value<(testAxis.empty()?1:2);++value) {
            ScalarContext proof;
            auto difference=proof.sub(proof.parse(actual.get<std::string>()),proof.parse(expected));
            if(!testAxis.empty())
                difference=proof.substitute(difference,{{std::string(testAxis),proof.integer(value)}});
            const auto verified=executePolynomials(proof,{{"entries",{proof.source(difference)}},
                {"variables",variables},{"rows",1},{"columns",1}},"rational_field").value();
            if(verified.at("fractions").front().at("numerator")!="0")return false;
        }
        return true;
    };
    auto secondInput=json{{"variables",{"q","v","a","j","s"}},{"entries",{"a^2/(2*(1+q))"}},
                           {"jet_rows",1},{"jet_columns",5},{"rational_action",1}};
    const auto second=compute(secondInput);
    const auto& secondMatrices=second.at("matrices");
    const auto& momenta=secondMatrices.at("momenta").at("entries");
    check(second.at("rational_action")==1&&second.at("energy_identity_residual")=="0"&&
          second.at("coverage")=="rational_formal_variation"&&identity(second.at("lagrangian_denominator"),"1+q",{"q"})&&
          identity(momenta.at(0),"a*v/(1+q)^2-j/(1+q)",{"q","v","a","j"})&&identity(momenta.at(1),"a/(1+q)",{"q","a"})&&
          identity(secondMatrices.at("highest_derivative_hessian").at("entries").front(),"1/(1+q)",{"q"})&&
          identity(second.at("entries").front(),"s/(1+q)-2*j*v/(1+q)^2-3*a^2/(2*(1+q)^2)+2*a*v^2/(1+q)^3",{"q","v","a","j"},"s"),
          "The second-order rational Euler–Lagrange and momentum identities did not match direct differentiation.");

    const auto third=compute({{"variables",{"q","v","a","j","s","u","w","t"}},
        {"entries",{"j^2/(2*(1+t))"}},{"jet_rows",1},{"jet_columns",7},{"rational_action",1},{"has_time",true}});
    check(third.at("derivative_order")==3&&third.at("time_translation_invariant")==0&&
          third.at("energy_identity_residual")=="0"&&
          identity(third.at("explicit_time_derivative"),"-j^2/(2*(1+t)^2)",{"j","t"})&&
          identity(third.at("entries").front(),"-w/(1+t)+3*u/(1+t)^2-6*s/(1+t)^3+6*j/(1+t)^4",{"u","s","j","t"},"w"),
          "The third-order timed rational action lost a highest-jet or energy identity.");

    const auto cancelled=compute({{"variables",{"q","v","a"}},{"entries",{"(q*v^2)/(2*q)"}},
        {"jet_rows",1},{"jet_columns",3},{"rational_action",1}});
    check(identity(cancelled.at("entries").front(),"-a",{"a"})&&
          std::ranges::any_of(cancelled.at("conditions"),[&](const auto& guard){
              return guard.at("relation")=="nonzero"&&identity(guard.at("expression"),"q",{"q"});
          }),"Rational variational cancellation dropped an original source exclusion.");

    secondInput["constraints"]={"q"};
    rejects([&]{(void)compute(secondInput);},1);
    secondInput.erase("constraints");
    secondInput["entries"]={"a^2/(1+j)"};
    rejects([&]{(void)compute(secondInput);},1);
#endif
}

void testDifferentialTransform() {
    const auto run=[](const json& input,const char* op,const char* map=nullptr) {
        ScalarContext context;
        json request={{"variables",{"x"}},{"entries",input},{"transform",op}};
        if(map)request["map"]=map;
        return executePolynomials(context,request,"operator_transform").value();
    };
    ScalarContext context;
    const auto matches=[&](const json& report,std::initializer_list<const char*> target) {
        check(report.at("verification")=="algebraic_certificate_verified"&&
              report.at("entries").size()==target.size(),"The differential transform has incorrect order.");
        std::size_t i=0;
        for(const auto* entry:target)
            check(context.zero(context.sub(context.parse(report.at("entries").at(i++).get<std::string>()),
                context.parse(entry)))=="proved","The exact transformed coefficient is incorrect.");
    };
    matches(run({"-1","x"},"derivative"),{"0","1"});
    matches(run({"-1","x"},"antiderivative"),{"0","-1","x"});
    matches(run({"0","1"},"derivative"),{"1"});
    matches(run({"-1","1"},"polynomial_pullback","x^2"),{"-2*x","1"});
    const auto pullback=run({"-1","x"},"polynomial_pullback","x^2-1");
    matches(pullback,{"-2*x","x^2-1"});
    check(pullback.at("conditions").size()==1,"The polynomial pullback must retain the preimage of a source singularity.");
    matches(run({"-1","x"},"polynomial_pullback","2"),{"0","1"});
    bool rejected=false;
    try {(void)run({"-1","x"},"polynomial_pullback","0");}
    catch(const Error& error){rejected=error.status==2;}
    check(rejected,"A constant map into a singular source point was accepted.");
}

void testDifferentialClosure() {
    const auto compute=[](const char* mode,const json& left,const json& right) {
        ScalarContext context;
        return executePolynomials(context,{{"variables",{"x"}},{"entries",left},
            {"right",right},{"closure",mode}},"operator_closure").value();
    };
    ScalarContext context;
    const auto checkCoefficients=[&](const json& report,std::initializer_list<const char*> expected) {
        check(report["verification"]=="algebraic_certificate_verified"&&report["entries"].size()==expected.size(),
              "The differential closure report has the wrong coefficient count.");
        std::size_t i=0;
        for(const auto* coefficient:expected)
            check(context.zero(context.sub(context.parse(report["entries"][i++].get<std::string>()),
                context.parse(coefficient)))=="proved","A differential closure coefficient failed exact comparison.");
    };
    const auto product=compute("product",{"-1","1"},{"-1","x"});
    checkCoefficients(product,{"-x-1","x"});
    check(product["state_dimension"]==1&&product["result_order"]==1&&!product["conditions"].empty(),
          "The product annihilator must retain the input leading coefficient guard.");
    const auto sum=compute("sum",{"-1","1"},{"-1","x"});
    checkCoefficients(sum,{"1","-x","x-1"});
    check(sum["conditions"].size()==1,"Intermediate rational row pivots must not become source conditions.");
    checkCoefficients(compute("sum",{"-1","1"},{"-1","1"}),{"-1","1"});
    checkCoefficients(compute("product",{"-1","1"},{"1","0","1"}),{"2","-2","1"});
    bool refused=false;
    try {(void)compute("product",{"1"},{"-1","1"});}
    catch(const Error& failure){refused=failure.status==1;}
    check(refused,"A zero-order operand is outside the closure contract.");
}

void testInterruptedKernel() {
    bool interrupt = true;
    ScalarContext c(false, [&](std::size_t) { if (interrupt) throw Error(6, "cancelled by test host"); });
    rejects([&] { (void)run(c, "first_integrals", {"-y", "x"}, {"x", "y"}, {{"degree", 2}}); }, 6);
    interrupt = false;
    check(run(c, "first_integrals", {"-y", "x"}, {"x", "y"}, {{"degree", 2}})["nullity"] == 1,
          "host cancellation polluted the next native calculation");
}
}

void testDifferentialJetRings() {
    {
        ScalarContext c;
        const auto normal = run(c, "differential_normal_form", {"y-x*x"},
            {"x","v","a","y","w","b"}, {{"jet_columns",3},
            {"queries",{"w-2*x*v","b-2*v*v-2*x*a","v"}},
            {"ranking","orderly"}});
        check(normal.at("coverage")=="complete_for_finite_jet_ideal", "incorrect finite jet scope");
        check(normal.at("prolonged_count")==3 && normal.at("jet_order")==2, "second jet not prolonged");
        check(equal(c,normal.at("entries").at(0),"0") && equal(c,normal.at("entries").at(1),"0"),
              "polynomial chain rule did not certify the first and second differentiated identities");
        check(equal(c,normal.at("entries").at(2),"v"), "unrelated jet must remain unresolved");
        check(normal.at("basis_certificates").size()==normal.at("basis").size() &&
              normal.at("query_certificates").size()==3, "missing finite jet membership certificates");
        const auto orderly = run(c, "differential_normal_form", {"x-w"},
            {"x","v","y","w"}, {{"jet_columns",2},{"queries",{"x"}},{"ranking","orderly"}});
        const auto elimination = run(c, "differential_normal_form", {"x-w"},
            {"x","v","y","w"}, {{"jet_columns",2},{"queries",{"x"}},{"ranking","elimination"}});
        check(equal(c,orderly.at("entries").front(),"x") && equal(c,elimination.at("entries").front(),"w"),
              "orderly and elimination rankings do not affect the leading derivative");
    }
    {
        ScalarContext c;
        const auto clock = run(c, "differential_normal_form", {"x-p*t*t"},
            {"x","v","a"}, {{"jet_columns",3},{"time","t"},{"parameters",{"p"}},{"queries",{"a-2*p"}}});
        check(equal(c,clock.at("entries").front(),"0"), "clock derivative or parameter constancy is incorrect");
        rejects([&]{run(c,"differential_normal_form",{"x"},{"x","x"},
                        {{"jet_columns",2},{"queries",{"x"}}});},1);
        rejects([&]{run(c,"differential_normal_form",{"x"},{"x","v"},
                        {{"jet_columns",2},{"queries",{"x"}},{"ranking","unknown"}});},1);
    }
    {
        ScalarContext c;
        const auto dae = run(c,"dae_jet_decompose",{"v*v-x"},
            {"x","v","a"},{{"jet_columns",3}});
        check(dae.at("component_count")==2 && dae.at("excluded_component_count")==0,
              "regular and singular nonlinear velocity strata should both survive");
        const auto& singular = dae.at("components").at(1);
        check(singular.at("rank")==0 && singular.at("projection").size()==1 &&
              equal(c,singular.at("projection").front(),"x"), "nonlinear singular stratum should force x=0");
        check(dae.at("components").at(0).at("projection_kind")=="elimination_ideal_on_rank_stratum",
              "regular stratum saturation evidence missing");

        const auto persistent=run(c,"dae_jet_decompose",{"v*v-x"}, {"x","v","a"},
            {{"jet_columns",3},{"persistent_rank",true},{"keep_order",2}});
        check(persistent.at("component_count")==2 && persistent.at("persistent_rank")==1,
              "persistent rank must retain admissible rank-zero jets");
        const auto& entries=persistent.at("components").at(1).at("projection");
        check(std::any_of(entries.begin(),entries.end(),[&](const auto& p){return equal(c,p,"a");}),
              "constant rank must prolong v=0 and derive a=0");

        const auto incompatible=run(c,"dae_jet_decompose",{"v*v-x","x-1"},
            {"x","v","a"},{{"jet_columns",3}});
        check(incompatible.at("component_count")==0 && incompatible.at("excluded_component_count")==2 &&
              incompatible.at("excluded_components").front().contains("certificate"),
              "inconsistent regular and singular strata must return contradiction witnesses");
    }
    {
        ScalarContext c;
        const auto dae = run(c,"dae_jet_decompose",{"u-y","x"},
            {"x","u","a","y","v","b"},{{"jet_columns",3}});
        check(dae.at("prolonged_count")==5 && dae.at("component_count")==1,
              "hidden constraints of a higher-index chain must follow from differentiated equations");
        const auto& equations=dae.at("entries");
        check(std::any_of(equations.begin(),equations.end(),[&](const auto& p){return equal(c,p,"y");}),
              "prolongation failed to recover hidden position constraint y=0");
    }
    {
        ScalarContext c;
        const auto discovery=run(c,"discover_invariant_branches",{"1","2*x"},{"x","y"});
        const auto& found=discovery.at("entries");
        for(const auto& polynomial:found)
            check(!equal(c,polynomial,"x"),"non-invariant coordinate must be rejected");
        check(std::any_of(found.begin(),found.end(),[&](const auto& p){return equal(c,p,"x*x-y");}),
              "quadratic invariant parabola was not discovered automatically");

        const auto rotation=run(c,"discover_invariant_branches",{"-y","x"},{"x","y"});
        check(std::any_of(rotation.at("components").begin(),rotation.at("components").end(),[](const auto& branch){
            return branch.at("kind")=="equilibrium_ideal" && branch.at("derivative_certificates").size()==2;
        }),"the codimension-two equilibrium ideal was not verified");
    }
}
#include "release_c_coupled_jets_tests.inc"
#include "release_d_field_certificates_tests.inc"
#include "release_d_focus_bifurcation_tests.inc"
#include "release_d_double_hopf_tests.inc"

int main() {
    try {
        testCoupledDifferentialCharts();
        testAnalyticDaeLifting();
        testDifferentialJetRings();
        testDifferentialCharacteristicDecomposition();
        testDifferentialRadicalCover();
        testTrajectoryRealSignsAndHiddenInput();
        testRankTwoPoissonAndRationalReduction();
        testRealTrajectoryProjectionAndPoissonBlocks();
        testPolynomials();
        testDifferentialOperators();
        testRationalDifferentialOperators();
        testFuchsianRankOneFactorization();
        testAlgebraicPoleExteriorFactorization();
        testAlgebraicPoleRankOneFactorization();
        testAutomaticFuchsianExteriorFactorization();
        testExteriorPowerOperatorFactorization();
        testPrimeFieldProjections();
        testPositiveDimensionalPrimeFieldDecomposition();
        testPrimeFieldPrimaryDecomposition();
        testPrimeFieldIdeals();
        testRational();
        testRationalField();
        testMultivariateFactorization();
        testRationalMatrix();
        testIdeals();
        testRootIsolation();
        testFirstIntegrals();
        testDiscoveryCertificates();
        testParameterCases();
        testDiagonalCases();
        testBoundedDiscovery();
        testAffineFlowEquivalence();
        testAuxiliaryTrajectory();
        testWordDependencies();
        testRationalSystemCases();
        testMultivariateRationalSystemCases();
        testConditionalLinearSystems();
        testExactFlowSearch();
        testPlanarDarbouxLines();
        testPlanarMultipliers();
        rationalConnectingOrbits();
        affineHeteroclinicConnection();
        testStageDFieldCertificates();
        testExactPlanarFocusBifurcation();
        testExactDoubleHopf();
        testAffineLinearOrbitClasses();
        testGlobalRadialOrbits();
        testPeriodicLyapunovExclusion();
        testVariableRateRadialOrbits();
        testGeodesicField();
        testRationalAnsatzMatching();
        testItoCoordinateTransform();
        testNondimensionalOde();
        testObservableEquation();
        testOdeTaylor();
        testLexicographicShapePosition();
        testZeroDimensionalRadical();
        testShapePrimaryDecomposition();
        testUnivariatePrimary();
        testMultivariatePrincipalPrimary();
        testRegularChains();
        testPolynomialParametricPrimeCover();
        testMonicLaurentPrimary();
        testSeparatedMonicPrimary();
        testMonicToricPrimary();
        testFiniteShapleyEffects();
        testPolynomialGaussianShapleyEffects();
        testDependentPolynomialDensityShapley();
        testRationalMapDimensionScaleBoxes();
        testStudentTShapleyEffects();
        testWideGenericPrimaryDecomposition();
        testReducedGenericPrimaryDecomposition();
        testGeneralPrimaryDecomposition();
        testSparseFinitePrimaryDecomposition();
        testGenericCoordinateFactorSplit();
        testDifferentialElimination();
        testTimeDependentLieSymmetry();
        testAffineRestrictions();
        testTimeDependentJetElimination();
        testDifferentialBranches();
        testDifferentialPrimeDecomposition();
        testExtendedDifferentialDecomposition();
        testControlledDifferentialDecomposition();
        testDifferentialSquareFreeSeeds();
        testExactDaeDecomposition();
        testProlongedDaeJetGraphs();
        testMeasuredDifferentialJetFiber();
        testTrajectoryIdentifiability();
        testImplicitInputLaw();
        testDifferentialIdentifiability();
        testDrivenDifferentialIdentifiability();
        testRegionalLyapunov();
        testDiagonalLyapunovSearch();
        testPoissonStructure();
        testPoissonSynthesis();
        testPoissonPotentialSynthesis();
        testAffineSdpLine();
        testDynamicsSosSearch();
        testConicCertificateSearch();
        testExponentialImproperQuadrature();
        testWeightedImproperQuadrature();
        testQuarticSos();
        testPlanarHopfCertificate();
        testDifferentialClosure();
        testDifferentialTransform();
        testVariationalJets();
        testHolonomicVariations();
        testRationalVariationalJets();
        testFormalAdjoints();
        testFuchsianMonodromy();
        testFuchsianMatrixMonodromy();
        testAutomaticNewtonBranches();
        testAlgebraicNewtonRefinement();
        testSeriesRecurrences();
        testIdealSyzygies();
        testNoetherJets();
        testInterruptedKernel();
        std::cout << "Verified native rational polynomial, ideal and first-integral operations.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
