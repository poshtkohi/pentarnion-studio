#include "symbolic_polynomials.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executePolynomials;
using Json = nlohmann::json;
using Rational = boost::multiprecision::cpp_rational;

void check(bool condition, const char* reason) {
    if (!condition) throw std::runtime_error(reason);
}

Json partition(ScalarContext& context,Json coeff,const Json& rhs=Json(nullptr),
               std::string_view operation="quadratic_root_partition") {
    Json request{{"variables",{"t"}},{"entries",std::move(coeff)}};
    if (!rhs.is_null()) request["rhs"] = rhs;
    std::optional<Json> result;
    try { result=executePolynomials(context,request,operation); }
    catch (const Error& error) { throw std::runtime_error(std::string(error.what())+" "+request.dump()); }
    check(result.has_value(),"The partition dropped the native operation.");
    return *result;
}

void boundariesAndSamples() {
    const Json coefficients = {"t","0","(t-1)/(t+1)"};
    ScalarContext context;
    const auto total = partition(context,coefficients);
    const auto& cells = total.at("cells");
    check(total.at("verification")=="exact_sturm_root_count_partition" &&
          total.at("coverage")=="complete_univariate_real_parameter" &&
          total.at("columns")==5 && cells.size()==7 && total.at("entries").size()==35,
          "Expected seven complete cells with their exact evidence.");
    check(total.at("conditions").empty() && !total.at("source_conditions").empty(),
          "Source denominator conditions did not survive in the classification.");
    check(cells[0].at("distinct_real_roots")==2 && cells[1].at("admitted")==false &&
          cells[1].at("classification")=="excluded" &&
          cells[2].at("distinct_real_roots")==0 && cells[2].at("distinct_complex_roots")==2 &&
          cells[3].at("classification")=="constant" &&
          cells[4].at("distinct_real_roots")==2 &&
          cells[5].at("classification")=="quadratic_repeated" &&
          cells[5].at("maximum_multiplicity")==2 &&
          cells[6].at("distinct_real_roots")==0,
          "A degree drop, repeated root or excluded point was misclassified.");
    check(cells[2].at("left_root")==1 && cells[2].at("right_root")==2 && cells[0].at("left_root")==0,
          "Interval boundaries are not linked to their ordered parameter roots.");
    const auto& samples = total.at("rational_samples").at("entries");
    check(total.at("rational_samples").at("rows")==4 && samples.size()==8,
          "Open cells lost their reusable rational samples.");
    for (std::size_t i=0; i<samples.size(); i+=2) {
        const auto row = std::stoul(samples[i].get<std::string>())-1;
        ScalarContext verifier;
        const auto specific = partition(verifier,coefficients,Json::array({samples[i+1]}));
        check(specific.at("specialized")==true &&
              specific.at("cells")[0].at("distinct_real_roots")==cells[row].at("distinct_real_roots") &&
              specific.at("cells")[0].at("classification")==cells[row].at("classification"),
              "Specializing a stored rational sample disagreed with the certified case.");
    }
    ScalarContext pole;
    check(partition(pole,coefficients,Json::array({"-1"})).at("cells")[0].at("admitted")==false,
          "Specialization illegally admitted a pole.");
    ScalarContext cancelled;
    check(partition(cancelled,{"t/t","1","0"},Json::array({"0"})).at("cells")[0].at("admitted")==false,
          "Cancellation erased the source domain exclusion.");
}

void cubicCells() {
    const auto cubic=[](Json coefficients,Json point=Json(nullptr)){
        ScalarContext context;
        return partition(context,std::move(coefficients),point,"cubic_root_partition");
    };
    const Json depressed={"1","0","-3","t"};
    const auto report=cubic(depressed);
    unsigned openChecks=0,doubleRoots=0;
    for(const auto& cell:report.at("cells")) {
        if(cell.at("kind")=="rational") {
            ++openChecks;
            const Rational sample(cell.at("sample").get<std::string>());
            check(cell.at("sturm_count_checked")==true&&
                  cell.at("distinct_real_roots")==((sample>-2&&sample<2)?3:1)&&
                  cell.at("distinct_complex_roots")==3,
                "Cubic rational cell sample disagreed with its independent Sturm root count.");
        }
        if(cell.at("classification")=="cubic_double") {
            ++doubleRoots;
            check(cell.at("distinct_real_roots")==2&&cell.at("distinct_complex_roots")==2&&
                  cell.at("maximum_multiplicity")==2,"The discriminant boundary lost the double root.");
        }
    }
    check(openChecks>=3&&report.at("sample_checks")==openChecks&&doubleRoots==2,
          "The cubic partition omitted its two discriminant boundaries or independent sample evidence.");

    const auto triple=cubic({"1","0","0","t"},Json::array({"0"}));
    check(triple.at("entries")==Json({"3","1","1","3","1"})&&triple.at("sample_checks")==1,
        "A triple root was not identified at an exact rational sample.");
    const auto repeated=cubic({"1","1-2*t","t^2-2*t","t^2"});
    check(std::ranges::any_of(repeated.at("cells"),[](const Json& cell){return cell.at("classification")=="cubic_triple";})&&
          std::ranges::any_of(repeated.at("cells"),[](const Json& cell){return cell.at("classification")=="cubic_double";}),
          "An identically zero discriminant hid changes in multiplicity.");
    const auto drop=cubic({"t","1","0","-1"},Json::array({"0"}));
    check(drop.at("entries")==Json({"2","2","2","1","1"}),"The cubic degree drop lost the quadratic root count.");
    const auto all=cubic({"t","t","0","0"},Json::array({"0"}));
    check(all.at("entries")==Json({"-1","-1","-1","-1","1"}),"The cubic family lost its zero polynomial boundary.");
    const auto pole=cubic({"t/t","0","0","0"},Json::array({"0"}));
    check(pole.at("entries")==Json({"-2","-2","-2","-2","0"})&&pole.at("sample_checks")==0,
          "Cancellation admitted an excluded cubic source specialization.");
    const auto irrational=cubic({"1","0","-t","1"});
    const auto root=std::ranges::find_if(irrational.at("cells"),[](const Json& cell) {
        return cell.at("classification")=="cubic_double";
    });
    check(root!=irrational.at("cells").end()&&root->at("kind")=="isolated_real_root",
          "An irrational cubic discriminant boundary was approximated or omitted.");
    const Rational lower(root->at("lower").get<std::string>()),upper(root->at("upper").get<std::string>());
    check(4*lower*lower*lower<27&&4*upper*upper*upper>27,
          "The exact boundary interval does not isolate the cubic discriminant root.");
}

void multivariateRootRegions() {
    const auto compile=[](Json entries,Json variables,Json rhs=Json(),
                          std::string_view operation="cubic_root_partition") {
        ScalarContext context;
        Json request{{"variables",std::move(variables)},{"entries",std::move(entries)}};
        if(!rhs.is_null())request["rhs"]=std::move(rhs);
        return executePolynomials(context,request,operation).value();
    };
    const Json uv={"u","v"},uvw={"u","v","w"};
    const Json family={"u","v","0","1"};
    const auto multiple=compile(family,uv);
    check(multiple.at("coverage")=="complete_multivariate_real_parameter_guards"&&
          multiple.at("parameter_count")==2&&multiple.at("rational_samples").at("columns")==3,
          "A multiparameter family lost its guard classification or sample coordinates.");
    const auto specialize=[&](Json point) {
        auto report=compile(family,uv,std::move(point));
        check(report.at("cells").size()==1&&report.at("sample_checks")==1,
              "A rational parameter point did not select one independently verified root-count region.");
        return report.at("entries");
    };
    check(specialize({"1","-3"})==Json({"3","3","3","1","1"}),"Three real cubic roots were missed.");
    check(specialize({"1","1"})==Json({"3","1","3","1","1"}),"The non-real conjugate pair was missed.");
    check(specialize({"2","-3"})==Json({"3","2","2","2","1"}),"The double cubic root was missed.");
    check(specialize({"0","-1"})==Json({"2","2","2","1","1"}),"The quadratic degree drop was missed.");
    check(specialize({"0","0"})==Json({"0","0","0","0","1"}),"The constant degree drop was missed.");

    const auto triple=compile({"u","v","0","w"},uvw,Json({"1","0","0"}));
    const auto linear=compile({"u","v","w","0"},uvw,Json({"0","0","1"}));
    const auto identity=compile({"u","v","w","0"},uvw,Json({"0","0","0"}));
    check(triple.at("entries")==Json({"3","1","1","3","1"})&&
          linear.at("entries")==Json({"1","1","1","1","1"})&&
          identity.at("entries")==Json({"-1","-1","-1","-1","1"}),
          "Triple roots, linear degree drops, and all-root loci must have distinct classifications.");

    const auto irrational=compile({"1","0","u^2-2"},uv,Json(),"quadratic_root_partition");
    const auto root=std::ranges::find_if(irrational.at("cells"),[](const auto& cell) {
        return cell.at("classification")=="quadratic_repeated";
    });
    check(root!=irrational.at("cells").end()&&irrational.at("feasibility_complete")==true&&
          root->at("feasibility_evidence")=="exact_sturm_slice"&&
          root->at("algebraic_slice").at("coordinate")==1,
          "An irrational parameter boundary lacks a verified algebraic slice witness.");

    const auto excluded=compile({"(u-v)/(u-v)","0","1"},uv,Json({"2","2"}),"quadratic_root_partition");
    const auto oppositeSign=compile({"u","0","1/(u-v)"},uv,Json({"1","2"}),"quadratic_root_partition");
    check(!excluded.at("source_conditions").empty()&&
          excluded.at("entries")==Json({"-2","-2","-2","-2","0"})&&excluded.at("sample_checks")==0&&
          oppositeSign.at("entries")==Json({"2","2","2","1","1"}),
          "The source pole or rational denominator orientation was lost.");

    ScalarContext context;
    context.condition("nonnegative",context.variable("v"));
    auto guard=executePolynomials(context,{{"variables",uv},{"entries",{"1","0","u"}},
                    {"rhs",{"0","-1"}}},"quadratic_root_partition").value();
    check(guard.at("entries")==Json({"-2","-2","-2","-2","0"}),
          "A supplied condition must exclude its negative half-space.");

    const auto escapedSlices=compile({"1","0","(u-7)^2+(v-5)^2"},uv,Json(),"quadratic_root_partition");
    check(escapedSlices.at("unresolved_regions").get<unsigned>()>0&&
          escapedSlices.at("feasibility_complete")==false&&
          escapedSlices.at("coverage")=="complete_multivariate_real_parameter_guards",
          "A failed witness search must not misstate classification coverage or feasibility.");
    const auto outsideSlices=compile({"1","0","(u-7)^2+(v-5)^2"},uv,Json({"7","5"}),"quadratic_root_partition");
    check(outsideSlices.at("entries")==Json({"2","1","1","2","1"}),
          "An unresolved guard region must remain reusable at a later exact specialization.");
}

void handlesOtherDegeneracies() {
    ScalarContext linear;
    const auto linear_drop=partition(linear,{"t","1","0"},Json::array({"0"}));
    check(linear_drop.at("cells")[0].at("classification")=="linear" &&
          linear_drop.at("entries")[0]=="1","Linear leading-coefficient drop was missed.");
    ScalarContext identity;
    const auto zero=partition(identity,{"0","0","t"},Json::array({"0"}));
    check(zero.at("cells")[0].at("classification")=="identically_zero" &&
          zero.at("entries")==Json({"-1","-1","-1","-1","1"}),
          "An identically zero polynomial did not represent all real and complex roots.");
    ScalarContext algebraic;
    const auto roots=partition(algebraic,{"1","0","t^2-2"});
    const auto& cells=roots.at("cells");
    check(cells.size()==5 && cells[1].at("classification")=="quadratic_repeated" &&
          cells[3].at("classification")=="quadratic_repeated" &&
          cells[2].at("distinct_real_roots")==2,
          "Irrational parameter boundaries were not retained exactly.");
    const Rational lower(cells[3].at("lower").get<std::string>()), upper(cells[3].at("upper").get<std::string>());
    check(lower>=0&&lower*lower<2&&upper*upper>2,"Exact bounds do not isolate the positive boundary.");

    ScalarContext guarded;
    guarded.condition("positive",guarded.variable("t"));
    const auto exactGuard=partition(guarded,{"1","0","0"});
    check(!exactGuard.at("cells")[0].at("admitted").get<bool>() &&
          !exactGuard.at("cells")[1].at("admitted").get<bool>() &&
           exactGuard.at("cells")[2].at("admitted").get<bool>(),
          "A strict inherited sign guard did not exclude its boundary.");
}
}

int main() {
    try {
        boundariesAndSamples();
        cubicCells();
        handlesOtherDegeneracies();
        multivariateRootRegions();
        std::cout<<"Verified quadratic real and complex root counts in exact parameter cells.\n";
    } catch (const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}

