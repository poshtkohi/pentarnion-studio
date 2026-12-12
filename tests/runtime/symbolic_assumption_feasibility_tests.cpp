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
using Json = nlohmann::json;
using Rational = boost::multiprecision::cpp_rational;

void check(bool condition, const char* reason) {
    if (!condition) throw std::runtime_error(reason);
}

Json atom(std::string op, std::string source, Json guards = Json::array()) {
    return {{"op",std::move(op)},{"slot",{{"entry",std::move(source)},{"guards",std::move(guards)}}}};
}
Json combine(std::string op, Json operands) {
    return {{"op",std::move(op)},{"operands",std::move(operands)}};
}
Json negate(Json operand) { return {{"op","not"},{"operand",std::move(operand)}}; }

Json assess(ScalarContext& c, const Json& condition, Json bindings = Json::object()) {
    const auto result = executePolynomials(c, {{"condition",condition},{"bindings",std::move(bindings)}},
                                          "symbolic_condition_feasibility");
    check(result.has_value(),"feasibility action was dropped");
    return *result;
}

void supportsAlgebraicWitnesses() {
    ScalarContext c;
    const auto positiveRoot = assess(c, combine("and", {atom("eq","x^2-2"),atom("gt","x")}));
    check(positiveRoot.at("status")=="feasible" && positiveRoot.at("satisfying_cells")==1,
          "positive square root was not the unique admissible assignment");
    check(positiveRoot.at("evidence")=="exact_sturm_sign_partition" &&
          positiveRoot.at("coverage")=="complete_univariate_real" &&
          positiveRoot.at("cells").size()==7,"root and open interval cells were omitted");
    const auto& root = positiveRoot.at("witness");
    const Rational lower(root.at("lower").get<std::string>()), upper(root.at("upper").get<std::string>());
    check(root.at("kind")=="isolated_real_root" && lower>=0 && lower*lower<2 && upper>0 && upper*upper>2,
          "root witness bounds do not independently bracket the positive square root");

    const auto sharedRoot = assess(c, combine("and", {atom("eq","x^2-1"),atom("eq","x^3-1")}));
    check(sharedRoot.at("status")=="feasible" && sharedRoot.at("satisfying_cells")==1,
          "shared roots were not combined across polynomials");

    const auto noNegativeSquare = assess(c,atom("lt","(x-1)^2"));
    check(noNegativeSquare.at("status")=="contradictory" && noNegativeSquare.at("cells").size()==3,
          "an even-multiplicity zero changed the sign of a square");

    const auto impossible = assess(c,combine("and",{atom("gt","x"),atom("lt","x-1"),atom("eq","x^2-2")}));
    check(impossible.at("status")=="contradictory" && impossible.at("satisfying_cells")==0 &&
          impossible.at("undefined_cells")==0,"disjoint exact intervals produced a false witness");

    const auto closeRoots=assess(c,atom("eq","x*(1000000000000*x-1)"));
    check(closeRoots.at("cells").size()==5&&closeRoots.at("satisfying_cells")==2,
          "close roots were not separated into distinct certified cells");
}

void respectsDomainAndLogic() {
    ScalarContext c;
    const auto zero = atom("eq","x");
    const auto pole = atom("eq","x/x-1");
    const auto absorbed = assess(c,combine("or",{pole,zero}));
    check(absorbed.at("status")=="feasible"&&absorbed.at("undefined_cells")==0&&absorbed.at("satisfying_cells")==3,
          "true disjunct failed to settle a pole cell");

    const auto excluded=assess(c,combine("and",{pole,zero}));
    check(excluded.at("status")=="contradictory" && excluded.at("undefined_cells")==1,
          "source cancellation introduced a false witness at the excluded point");
    const auto persistedGuard=atom("eq","0",{{{"relation","nonzero"},{"expression","x"}}});
    const auto explicitlyExcluded=assess(c,combine("and",{persistedGuard,zero}));
    check(explicitlyExcluded.at("status")=="contradictory"&&explicitlyExcluded.at("undefined_cells")==1,
          "serialized predicate exclusion was not reopened");
    const auto notPole=assess(c,negate(pole));
    check(notPole.at("status")=="contradictory"&&notPole.at("undefined_cells")==1,
          "negation created a witness where the source predicate is undefined");

    const auto negative = assess(c,atom("lt","1/x"));
    check(negative.at("witness").at("kind")=="rational" &&
          Rational(negative.at("witness").at("sample").get<std::string>())<0,
          "rational comparisons ignored the denominator sign");

    const auto collapse = assess(c,pole,{{"x","0"}});
    check(collapse.at("status")=="contradictory" && collapse.at("undefined_cells")==1,
          "specialization at an excluded denominator yielded a value");
    const auto impossibleDenominator=assess(c,atom("eq",
        "((x+1)*(x-1)-(x^2-1))/((x+1)*(x-1)-(x^2-1))-1"));
    check(impossibleDenominator.at("status")=="contradictory" && impossibleDenominator.at("undefined_cells")==1,
          "identically zero denominator survived rational feasibility");
}

void assessesDomainAndPropertyPredicates() {
    ScalarContext c;
    const auto membership = atom("defined","1/x");
    auto zero=assess(c,membership,{{"x","0"}});
    check(zero.at("status")=="contradictory"&&zero.at("undefined_cells")==0&&zero.at("unresolved_cells")==0,
          "an exact domain violation was not classified as false by membership");
    const auto excludedPoint=assess(c,negate(membership));
    check(excludedPoint.at("status")=="feasible"&&excludedPoint.at("witness").at("kind")=="isolated_real_root",
          "negated domain membership did not locate the pole");

    const auto property=[](std::string truth,std::string evidence) -> Json {
        return {{"op","algebra_property"},{"property","associative"},{"algebra_hash",std::string(64,'a')},
                {"truth",std::move(truth)},{"evidence",std::move(evidence)}};
    };
    const auto unproved=property("unknown","unproved");
    const auto disproved=property("false","exact_counterexample");
    check(assess(c,unproved).at("status")=="unknown",
          "an unproved algebra property was treated as contradictory");
    check(assess(c,disproved).at("status")=="contradictory",
          "an exact counterexample was not carried into feasibility");
    check(assess(c,combine("and",{unproved,atom("lt","x*x")})).at("status")=="contradictory",
          "a false real comparison should absorb an unproved algebra property");
    const auto witness=assess(c,combine("or",{unproved,atom("gt","x")}));
    check(witness.at("status")=="feasible"&&witness.at("coverage")=="partial_univariate_real"&&
          witness.at("unresolved_cells")==2&&witness.at("evidence")=="exact_satisfying_witness",
          "real witness should coexist with genuinely unresolved cells");
    bool invalid=false;
    try { (void)assess(c,property("true","exact_counterexample")); }
    catch (const Error& error) { invalid=error.status==1; }
    check(invalid,"an invalid algebra evidence claim was accepted");
}

void assessesAffineRealRegions() {
    ScalarContext c;
    const auto constraints = combine("and", {atom("eq","x+y-1"), atom("eq","x-y+1/3"), atom("gt","x")});
    const auto feasible = assess(c, constraints);
    check(feasible.at("coverage")=="complete_multivariate_affine_real" &&
          feasible.at("evidence")=="exact_affine_sign_partition" && feasible.at("status")=="feasible" &&
          feasible.at("satisfying_cells")==1, "an exact affine intersection was not certified");
    const auto& witness = feasible.at("witness");
    check(witness.at("kind")=="rational_tuple" && witness.at("assignment").at("x")=="1/3" &&
          witness.at("assignment").at("y")=="2/3", "affine witness failed the original equalities");

    const auto inconsistent = assess(c, combine("and", {atom("gt","x-y"), atom("ge","y-z"), atom("ge","z-x")}));
    check(inconsistent.at("status")=="contradictory" && inconsistent.at("satisfying_cells")==0 &&
          inconsistent.at("undefined_cells")==0, "strict cyclic constraints produced a false witness");

    const auto boundaries = assess(c, combine("or", {atom("eq","x"), atom("eq","y"), atom("eq","x+y")}));
    check(boundaries.at("cells").size()==13 && boundaries.at("satisfying_cells")==7,
          "the sign partition missed an open sector or boundary");
    const auto unbounded = assess(c, combine("and", {atom("ge","x-10*y"), atom("gt","y-3")}));
    const auto& example = unbounded.at("witness").at("assignment");
    const Rational x(example.at("x").get<std::string>()), y(example.at("y").get<std::string>());
    check(x >= 10*y && y > 3, "an unbounded affine region received an invalid witness");

    const auto barelyOpen = assess(c, combine("and", {atom("gt","x-y"), atom("lt","x-y-1/1000000000000"),
                                                      atom("eq","x+y-1")}));
    const auto& narrow = barelyOpen.at("witness").at("assignment");
    const Rational closeX(narrow.at("x").get<std::string>()), closeY(narrow.at("y").get<std::string>());
    check(closeX + closeY == 1 && closeX > closeY && closeX-closeY < Rational("1/1000000000000"),
          "an affine witness lost exact precision at a strict bound");
}

void assessesAffineDenominatorsAndEvidence() {
    ScalarContext c;
    const auto ratio = atom("gt","-(x+y)/(x-y)");
    const auto positiveSum = atom("gt","x+y");
    const auto pair = combine("and", {ratio, positiveSum});
    const auto positive = assess(c, pair);
    const auto& point = positive.at("witness").at("assignment");
    const Rational x(point.at("x").get<std::string>()), y(point.at("y").get<std::string>());
    check(x+y > 0 && x-y < 0, "an affine comparison ignored the original numerator or denominator orientation");

    const auto cancellation = atom("eq","(x-y)/(x-y)-1");
    const auto equality = atom("eq","x-y");
    const auto excluded = assess(c, combine("and", {cancellation, equality}));
    check(excluded.at("status")=="contradictory" && excluded.at("undefined_cells")==1,
          "a cancelled multivariate denominator lost its exclusion");
    const auto membership = assess(c, negate(atom("defined","1/(x-y)")));
    check(membership.at("status")=="feasible" && membership.at("satisfying_cells")==1 &&
          membership.at("undefined_cells")==0, "negated affine domain membership failed to find the excluded line");
    const auto disjunction = assess(c, combine("or",{cancellation, equality}));
    check(disjunction.at("status")=="feasible" && disjunction.at("satisfying_cells")==3 &&
          disjunction.at("undefined_cells")==0, "domain exclusion incorrectly escaped a true disjunct");

    const Json unproved = {{"op","algebra_property"},{"property","associative"},{"algebra_hash",std::string(64,'a')},
                           {"truth","unknown"},{"evidence","unproved"}};
    const auto unknown = assess(c, combine("or", {unproved, atom("gt","x+y")}));
    check(unknown.at("status")=="feasible" && unknown.at("coverage")=="partial_multivariate_affine_real" &&
          unknown.at("evidence")=="exact_satisfying_witness" && unknown.at("unresolved_cells")==2,
          "unproved algebra-property evidence was confused with an affine proof");

    const auto nonlinear = assess(c, atom("gt","x/(x^3+y^3+z^3+1)"));
    check(nonlinear.at("status")=="unknown", "nonaffine source domain was silently broadened");
    const auto tooMany = assess(c, atom("ge","a+b+c+d+e+f+g+h+i"));
    check(tooMany.at("status")=="unknown", "too many unbound variables bypassed the affine bounds");
    const auto reduced = assess(c, combine("and",{atom("gt","x-y"),atom("lt","x-1")}), {{"y","1/3"}});
    check(reduced.at("status")=="feasible" && reduced.at("coverage")=="complete_univariate_real",
          "binding an affine symbol did not preserve the existing univariate route");
}

Json familyTest(ScalarContext& context, std::string_view property, Json entries,
                std::size_t dimension = 2, Json guards = Json::array()) {
    const auto generated = executePolynomials(context,
        {{"parameter","t"},{"property",property},{"dimension",dimension},{"entries",std::move(entries)},
         {"conditions",std::move(guards)}}, "symbolic_algebra_property_family");
    check(generated.has_value(), "algebra property family operation was dropped");
    return generated->at("condition");
}

void assessesOneParameterAlgebraProperties() {
    ScalarContext c;
    const Json family = {"1","0","0","0", "0","1","t","0"};
    const auto associative = familyTest(c, "associative", family);
    const auto two = assess(c, associative);
    check(two.at("status")=="feasible" && two.at("satisfying_cells")==2,
          "associativity was not classified at both exceptional parameters");
    const auto commutative = familyTest(c, "commutative", family);
    check(assess(c, commutative).at("satisfying_cells")==1 &&
          assess(c, commutative, {{"t","0"}}).at("status")=="contradictory" &&
          assess(c, commutative, {{"t","1"}}).at("status")=="feasible",
          "ordered basis columns gave incorrect commutativity");
    check(assess(c, associative, {{"t","1/2"}}).at("status")=="contradictory",
          "generic nonassociativity was falsely certified");
    check(assess(c, familyTest(c,"alternative",family)).at("satisfying_cells")==2 &&
          assess(c, familyTest(c,"flexible",family)).at("satisfying_cells")==2,
          "polarized alternative or flexible identities lost a basis pair");

    Json rational = family;
    rational[6]="t/(t-2)";
    const auto guarded = familyTest(c,"associative",rational);
    const auto one = assess(c,guarded);
    check(one.at("satisfying_cells")==1 && one.at("undefined_cells")==1 &&
          assess(c,guarded,{{"t","0"}}).at("status")=="feasible",
          "rational identity and original denominator were not kept distinct");
    const auto pole = assess(c,negate(guarded),{{"t","2"}});
    check(pole.at("status")=="contradictory" && pole.at("undefined_cells")==1,
          "negating an algebra identity incorrectly admitted an excluded table");

    rational[6]="(t-2)/(t-2)";
    const auto cancelled = assess(c,familyTest(c,"associative",rational));
    check(cancelled.at("satisfying_cells")==2 && cancelled.at("undefined_cells")==1,
          "cancelling a table coefficient erased its original domain");
    const auto retainedGuard = familyTest(c,"associative",family,2,
        {{{"relation","nonzero"},{"expression","t"}}});
    check(assess(c,retainedGuard).at("satisfying_cells")==1,
          "a serialized table exclusion was not propagated to the predicate");

    Json five = Json::array();
    for (std::size_t i=0;i<125;++i) five.push_back("0");
    five[0]="t";
    check(assess(c,familyTest(c,"associative",five,5)).at("witness").at("kind")=="closed",
          "a five-coordinate associative family was not recognized identically");
    bool invalid=false;
    try {
        rational[6]="t+s";
        (void)familyTest(c,"associative",rational);
    } catch (const Error& failure) { invalid=failure.status==1; }
    check(invalid,"a second parameter bypassed the rational family contract");
}

Json boxed(ScalarContext& context,Json condition,Json domain,
           unsigned maxBoxes=128,unsigned maxDepth=16,Json bindings=Json::object()) {
    return executePolynomials(context,{{"condition",std::move(condition)},{"bindings",std::move(bindings)},
        {"box",std::move(domain)},{"max_boxes",maxBoxes},{"max_depth",maxDepth}},"symbolic_condition_feasibility").value();
}

void verifiesNonlinearRationalBoxes() {
    ScalarContext context;
    const Json domain={{"x",{0,1}},{"y",{-1,1}}};
    const auto impossible=atom("le","x^2-x+y^2+1/3");
    const auto exclusion=boxed(context,impossible,domain);
    check(exclusion.at("status")=="contradictory"&&exclusion.at("evidence")=="exact_rational_box_exclusion"&&
          exclusion.at("coverage")=="complete_rational_box"&&exclusion.at("examined_boxes").get<int>()>1&&
          exclusion.at("unresolved_cells")==0&&exclusion.at("domain").at("y")==Json{"-1","1"},
          "exact subdivision did not exclude a strictly positive quadratic on the entire input box");
    const auto limited=boxed(context,impossible,domain,1);
    check(limited.at("status")=="unknown"&&limited.at("execution")=="partial"&&limited.at("unresolved_cells")==2,
          "a box budget expired without retaining both unresolved children");

    const auto inside=boxed(context,atom("lt","x^2+y^2-1/20"),{{"x",{0,1}},{"y",{0,1}}});
    const auto assignment=inside.at("witness").at("assignment");
    const Rational x(assignment.at("x").get<std::string>()),y(assignment.at("y").get<std::string>());
    check(inside.at("status")=="feasible"&&inside.at("evidence")=="exact_satisfying_witness"&&
          inside.at("examined_boxes").get<int>()>1&&x>=0&&x<=1&&y>=0&&y<=1&&x*x+y*y<Rational(1)/20,
          "the search missed or misstated its independently checked rational tuple");

    const auto isolated=combine("and",{atom("eq","x^2-2"),atom("eq","y")});
    const auto uncertain=boxed(context,isolated,{{"x",{1,2}},{"y",{-1,1}}},128,6);
    check(uncertain.at("status")=="unknown"&&uncertain.at("unresolved_cells").get<int>()>0&&
          uncertain.at("witness").empty(),"an isolated irrational solution was treated as decided");

    const Json poleBox={{"x",{0,0}},{"y",{-1,1}}};
    const auto guarded=atom("ge","y",{{{"relation","nonzero"},{"expression","x"}}});
    const auto pole=boxed(context,negate(guarded),poleBox);
    check(pole.at("status")=="contradictory"&&pole.at("evidence")=="exact_undefined_box"&&
          pole.at("undefined_cells")==1&&pole.at("excluded_cells")==0,
          "negation turned a uniformly undefined denominator exclusion into a true or false comparison");
    const auto absorbed=boxed(context,combine("and",{guarded,atom("gt","y^2-2")}),poleBox);
    check(absorbed.at("evidence")=="exact_rational_box_exclusion"&&absorbed.at("undefined_cells")==0,
          "a provably false conjunct did not dominate an undefined comparison");
    const auto mayBeFalse=boxed(context,negate(guarded),{{"x",{-1,1}},{"y",{-1,1}}});
    check(mayBeFalse.at("status")=="feasible"&&mayBeFalse.at("witness").contains("assignment"),
          "an interval crossing the pole prevented discovery of a valid point on a neighboring box");

    const auto exactBounds=boxed(context,atom("lt","x^2+y-1"),{{"x",{"1/3","1/3"}},{"y",{"1/7","1/7"}}});
    check(exactBounds.at("status")=="feasible"&&exactBounds.at("witness").at("assignment").at("x")=="1/3",
          "rational singleton endpoints were rounded");
    const auto specialized=boxed(context,atom("gt","x^2+y"),{{"x",{1,2}}},64,8,{{"y","-2"}});
    check(specialized.at("status")=="feasible"&&specialized.at("witness").at("assignment").size()==1,
          "applying bindings did not remove the bound coordinate from the box");
    check(boxed(context,impossible,{{"x",{1,0}},{"y",{0,1}}}).at("status")=="unknown",
          "reversed box bounds bypassed validation");
}

void verifiesUnboundedNonlinearCharts() {
    ScalarContext c;
    const auto curve=assess(c,combine("and",{
        atom("eq","y-x^2"),atom("gt","y-2"),atom("lt","x")}));
    check(curve.at("status")=="feasible"&&curve.at("coverage")=="complete_polynomial_graph_real"&&
          curve.at("witness").at("kind")=="rational_tuple",
          "An unbounded polynomial graph did not retain an exact rational witness.");
    const auto& point=curve.at("witness").at("assignment");
    const Rational x(point.at("x").get<std::string>()),y(point.at("y").get<std::string>());
    check(x<0&&y==x*x&&y>2,"The graph witness does not satisfy the original nonlinear conditions.");

    const auto finite=assess(c,combine("and",{
        atom("eq","x^2-2"),atom("eq","y-x^3"),atom("gt","y")}));
    check(finite.at("status")=="feasible"&&finite.at("satisfying_cells")==1&&finite.at("cells").size()==2&&
          finite.at("witness").at("kind")=="isolated_algebraic_tuple"&&
          finite.at("graph_certificate").at("graph_in_original").size()==2,
          "The positive irrational tuple was not isolated and its ideal certificate retained.");
    const auto proof=finite.at("witness");
    const Rational lower(proof.at("lower").get<std::string>()),upper(proof.at("upper").get<std::string>());
    const Rational squared=proof.at("parameter")=="x"?2:8;
    check(lower>=0&&lower*lower<squared&&upper*upper>squared,
          "The algebraic parameter bracket does not contain the matching positive root.");

    const auto noReal=assess(c,combine("and",{atom("eq","x^2+1"),atom("eq","y-x^3")}));
    check(noReal.at("status")=="contradictory"&&noReal.at("coverage")=="complete_polynomial_graph_real"&&
          noReal.at("cells").empty(),"Nonreal roots were counted as real points on a verified graph.");
    const auto poles=assess(c,combine("and",{
        atom("eq","x^2-2"),atom("eq","y-x^3"),atom("gt","1/(y-2*x)")}));
    check(poles.at("status")=="contradictory"&&poles.at("undefined_cells")==2,
          "Restricting an atom to a graph hid a denominator zero.");
    const auto disjunction=assess(c,combine("or",{atom("eq","x^2-2"),atom("eq","y-x^3")}));
#ifdef PENTA_HAVE_FLINT
    check(disjunction.at("status")=="feasible"&&disjunction.at("coverage")=="complete_bivariate_real",
          "A disjunction was incorrectly restricted to one of its equality branches.");
#else
    check(disjunction.at("status")=="unknown",
          "An equality from just one disjunct was unsafely used to restrict the entire condition.");
#endif
    const auto unit=assess(c,combine("and",{atom("eq","y-x^2"),atom("eq","y-x^2-1")}));
    check(unit.at("status")=="contradictory"&&unit.at("evidence")=="exact_polynomial_unit_ideal",
          "The necessary nonlinear equations did not prove the unit ideal.");
}

#ifdef PENTA_HAVE_FLINT
Json quantified(ScalarContext& context,const Json& predicate,Json prefix,Json bindings=Json::object()) {
    return executePolynomials(context,{{"condition",predicate},{"bindings",std::move(bindings)},
        {"projection",{{"parameter","x"},{"prefix",std::move(prefix)}}}},"symbolic_condition_feasibility").value();
}

Json quantifiedPlane(ScalarContext& context,const Json& predicate,bool existential=true) {
    return executePolynomials(context,{{"condition",predicate},
        {"projection",{{"parameters",{"x","y"}},{"prefix",Json::array({{
            {"kind",existential?"exists":"forall"},{"variable","z"}}})}}}},
        "symbolic_condition_feasibility").value();
}

void projectsConnectedParameterPlanes() {
    ScalarContext c;
    const auto disk=quantifiedPlane(c,atom("eq","x^2+y^2+z^2-1"));
    check(disk.at("status")=="feasible"&&disk.at("coverage")=="complete_real_parameter_plane_projection"&&
          disk.at("parameter_dimension")==2&&disk.at("projection_complete")==true&&
          disk.at("region_connectivity_complete")==true&&disk.at("region_count")==1,
          "The projected disk did not retain an exact connected component.");
    check(disk.at("region_samples").front().size()==3&&disk.at("adjacency").size()>0&&
          disk.at("regions").front().at("sample").contains("assignment"),
          "The disk lost its two-coordinate sample or seam certificates.");

    const auto exterior=quantifiedPlane(c,atom("ge","x^2+y^2+z^2-1"),false);
    check(exterior.at("projection_complete")==true&&exterior.at("region_connectivity_complete")==true&&
          exterior.at("region_count")==1,
          "The universally projected closed exterior of the unit disk was split.");

    const auto escape=quantifiedPlane(c,combine("and",{
        atom("eq","z"),combine("or",{
            atom("eq","x*y-1"),combine("and",{atom("eq","x"),atom("eq","y")})})}));
    check(escape.at("projection_complete")==true&&escape.at("region_connectivity_complete")==true&&
          escape.at("region_count")==3&&escape.at("adjacency").size()==2,
          "Unbounded branches were attached to the origin or finite seam evidence was not certified.");

    const auto punctured=quantifiedPlane(c,combine("and",{
        atom("eq","x^2+y^2-1"),atom("ne","y"),atom("eq","z")}));
    check(punctured.at("projection_complete")==true&&punctured.at("region_connectivity_complete")==true&&
          punctured.at("region_count")==2,
          "Two open semicircles were joined across excluded boundary points.");
}

void eliminatesRealQuantifiersAndJoinsConnectedCells() {
    ScalarContext context;
    const Json exists=Json::array({Json{{"kind","exists"},{"variable","y"}}});
    const Json forall=Json::array({Json{{"kind","forall"},{"variable","y"}}});
    const auto limited=quantified(context,combine("and",{atom("eq","y^2-x"),atom("lt","x-2")}),exists);
    check(limited.at("coverage")=="complete_real_quantifier_projection"&&
          limited.at("projection_complete")==true&&limited.at("region_count")==1,
          "Exact existential projection failed to join its true endpoint to an open interval.");
    const auto& region=limited.at("regions").front();
    const Rational sample(region.at("sample").at("sample").get<std::string>());
    check(region.at("lower").at("sample")=="0"&&region.at("upper").at("sample")=="2"&&
          region.at("lower_closed")==true&&region.at("upper_closed")==false&&sample>0&&sample<2,
          "Projected component endpoints or its independently checked rational sample are wrong.");
    check(limited.at("region_samples").size()==limited.at("cells").size()&&
          limited.at("lifted_cells").size()>limited.at("cells").size(),
          "Projection discarded its lifting certificate or plotting samples.");

    const auto irrational=quantified(context,atom("eq","y^2-x^2+2"),exists);
    const auto& left=irrational.at("regions").at(0);
    const auto& right=irrational.at("regions").at(1);
    const auto& negative=left.at("upper");
    const auto& positive=right.at("lower");
    const Rational lo(positive.at("lower").get<std::string>()),hi(positive.at("upper").get<std::string>());
    const Rational nlo(negative.at("lower").get<std::string>()),nhi(negative.at("upper").get<std::string>());
    check(irrational.at("region_count")==2&&left.at("lower").is_null()&&right.at("upper").is_null()&&
          left.at("upper_closed")==true&&right.at("lower_closed")==true&&lo>0&&lo*lo<2&&hi*hi>2&&
          nhi<0&&nlo*nlo>2&&nhi*nhi<2,
          "Two unbounded projected components lost their independently checked algebraic endpoints.");

    const auto nonpositive=quantified(context,atom("ge","y^2-x"),forall);
    check(nonpositive.at("region_count")==1&&nonpositive.at("regions").front().at("lower").is_null()&&
          nonpositive.at("regions").front().at("upper").at("sample")=="0"&&
          nonpositive.at("regions").front().at("upper_closed")==true,
          "Universal elimination retained a counterexample or omitted the equality boundary.");

    const auto finite=quantified(context,combine("and",{atom("eq","y"),atom("eq","x*(x^2-1)")}),exists);
    check(finite.at("region_count")==3&&finite.at("satisfying_cells")==3&&
          finite.at("regions").at(1).at("kind")=="point"&&finite.at("regions").at(1).at("sample").at("sample")=="0",
          "Disconnected isolated points were incorrectly merged.");

    const auto pole=atom("eq","y/y-1");
    const auto all=quantified(context,pole,forall);
    const auto some=quantified(context,pole,exists);
    check(all.at("undefined_cells")==1&&all.at("satisfying_cells")==0&&
          some.at("region_count")==1&&some.at("regions").front().at("lower").is_null()&&
          some.at("regions").front().at("upper").is_null(),
          "Elimination treated a source pole as a true universal assertion or ignored an existential witness.");

    const auto scoped=atom("eq","y^2-x-t");
    check(quantified(context,scoped,exists,{{"t","1/3"}}).at("region_count")==1&&
          quantified(context,scoped,exists).at("status")=="unknown",
          "Specialization failed to close an extra bound coordinate or accepted an undeclared free one.");
    check(quantified(context,atom("eq","y^7-x"),exists).at("status")=="unknown",
          "A projection beyond the supported input degree was falsely certified.");
}

void eliminatesTwoQuantifiersInDeclaredOrder() {
    ScalarContext context;
    const Json forallExists=Json::array({Json{{"kind","forall"},{"variable","y"}},
                                         Json{{"kind","exists"},{"variable","z"}}});
    const Json existsForall=Json::array({Json{{"kind","exists"},{"variable","z"}},
                                         Json{{"kind","forall"},{"variable","y"}}});
    const auto predicate=atom("eq","z^2-y^2-x");
    const auto first=quantified(context,predicate,forallExists);
    const auto reversed=quantified(context,predicate,existsForall);
    check(first.at("region_count")==1&&first.at("regions").front().at("lower").at("sample")=="0"&&
          first.at("regions").front().at("lower_closed")==true&&first.at("regions").front().at("upper").is_null()&&
          first.at("quantifiers").front().at("variable")=="y"&&first.contains("inner_quantified_cells")&&
          reversed.at("projection_complete")==true&&reversed.at("status")=="contradictory",
          "Nested quantification changed the declared order or lost a projected boundary.");
    const auto unsupported=quantified(context,atom("eq","z^3-y^2-x"),forallExists);
    check(unsupported.at("status")=="unknown","The innermost degree restriction was bypassed.");
}

void classifiesBivariateProjectionAndAlgebraicFibres() {
    ScalarContext c;
    const auto feasible=assess(c,combine("and",{
        atom("gt","x*y-1000"),atom("gt","x"),atom("gt","y")}));
    check(feasible.at("status")=="feasible"&&feasible.at("coverage")=="complete_bivariate_real"&&
          feasible.at("evidence")=="exact_projection_and_algebraic_lifting"&&
          feasible.at("witness").at("kind")=="rational_tuple",
          "An unbounded bivariate region did not produce a rational witness.");
    const auto& sample=feasible.at("witness").at("assignment");
    const Rational x(sample.at("x").get<std::string>()),y(sample.at("y").get<std::string>());
    check(x>0&&y>0&&x*y>1000,"The CAD witness does not satisfy the original inequalities.");

    const auto impossible=assess(c,combine("and",{
        atom("gt","x*y-1"),atom("gt","x"),atom("lt","y")}));
    check(impossible.at("status")=="contradictory"&&impossible.at("coverage")=="complete_bivariate_real"&&
          impossible.at("stacks").size()==3&&impossible.at("satisfying_cells")==0,
          "The whole-plane certificate missed or overclaimed a hyperbolic region.");

    const auto irrational=assess(c,combine("or",{
        combine("and",{atom("eq","x^2-2"),atom("eq","y^2-x"),atom("gt","x"),atom("gt","y")}),
        combine("and",{atom("eq","x^2-2"),atom("eq","y^2+x"),atom("gt","x"),atom("gt","y")})}));
    check(irrational.at("coverage")=="complete_bivariate_real"&&irrational.at("status")=="feasible"&&
          irrational.at("satisfying_cells")==1&&irrational.at("witness").at("kind")=="bivariate_algebraic_tuple",
          "Algebraic lifting admitted a conjugate or missed the sole nested radical solution.");
    const auto& coords=irrational.at("witness").at("coordinates");
    const Rational xl(coords.at("x").at("lower").get<std::string>()),xu(coords.at("x").at("upper").get<std::string>());
    const Rational yl(coords.at("y").at("lower").get<std::string>()),yu(coords.at("y").at("upper").get<std::string>());
    check(xl>0&&xl*xl<2&&xu*xu>2&&yl>0&&yl*yl*yl*yl<2&&yu*yu*yu*yu>2,
          "Isolating brackets do not contain the independently checked positive radicals.");

    const auto guard=assess(c,combine("and",{
        atom("eq","x^2-2"),atom("eq","y^2-3"),atom("eq","(x^2-2)/(x^2-2)-1")}));
    check(guard.at("status")=="contradictory"&&guard.at("coverage")=="complete_bivariate_real"&&
          guard.at("undefined_cells")==4,"Cancellation removed poles on algebraic sections.");

    const auto drop=assess(c,combine("and",{atom("gt","x*y-1"),atom("ge","x"),atom("le","x")}));
    check(drop.at("status")=="contradictory"&&drop.at("coverage")=="complete_bivariate_real"&&
          drop.at("stacks").at(1).at("fibre").size()==1,
          "Lifting over a vanishing leading coefficient retained a spurious root.");
    const auto squared=assess(c,atom("lt","(x-y)^2"));
    check(squared.at("status")=="contradictory"&&squared.at("cells").size()==3,
          "The CAD proof replaced a repeated polynomial by a sign-changing factor.");
        const auto sextic=assess(c,atom("lt","x^6+y^6+1"));
    check(sextic.at("status")=="contradictory"&&sextic.at("coverage")=="complete_bivariate_real",
          "A sextic without real zeros did not receive a bivariate certificate.");
    check(assess(c,atom("lt","x^7+y^7")).at("status")=="unknown",
          "A polynomial beyond the documented projection bounds was overclaimed.");
}

void classifiesCoupledQuadraticFibres() {
    ScalarContext c;
    const auto empty=assess(c,atom("lt","x^2+y^2+z^2+1"));
    check(empty.at("status")=="contradictory"&&empty.at("coverage")=="complete_trivariate_real"&&
          empty.at("satisfying_cells")==0,"A globally positive quadratic was allowed to be negative.");

    const auto liftAxis=assess(c,atom("lt","x^2+y^3+z^3+1"));
    check(liftAxis.at("status")=="feasible"&&liftAxis.at("lift_axis")=="x"&&
          liftAxis.at("witness").at("kind")=="rational_tuple",
          "The lifting axis was not selected or the permuted witness was not rational.");
    const auto& sample=liftAxis.at("witness").at("assignment");
    const Rational x(sample.at("x").get<std::string>()),y(sample.at("y").get<std::string>()),
                   z(sample.at("z").get<std::string>());
    check(x*x+y*y*y+z*z*z+1<0,"Permuting the lifting axis scrambled the original witness coordinates.");

    const auto nested=assess(c,combine("or",{
        combine("and",{atom("eq","x^2-2"),atom("eq","y-1"),atom("eq","z^2-x*y"),atom("gt","x"),atom("gt","z")}),
        combine("and",{atom("eq","x^2-2"),atom("eq","y-1"),atom("eq","z^2+x*y"),atom("gt","x")})}));
    check(nested.at("status")=="feasible"&&nested.at("coverage")=="complete_trivariate_real"&&
          nested.at("satisfying_cells")==1&&nested.at("witness").at("kind")=="trivariate_algebraic_tuple",
          "A nested quadratic fibre missed its isolated real point or admitted a conjugate.");
    const auto& coordinates=nested.at("witness").at("coordinates");
    const Rational lower(coordinates.at("z").at("lower").get<std::string>()),
                   upper(coordinates.at("z").at("upper").get<std::string>());
    check(lower>0&&lower*lower*lower*lower<2&&upper*upper*upper*upper>2,
          "The isolated quadratic fibre did not enclose the independently checked positive fourth root.");

    const auto common=assess(c,combine("and",{
        atom("ge","z^2-x"),atom("le","z^2-x"),atom("ge","z^2-y"),atom("le","z^2-y"),atom("ne","x-y")}));
    check(common.at("status")=="contradictory"&&common.at("coverage")=="complete_trivariate_real",
          "The pairwise resultant missed a shared quadratic root or separated an identical pair.");

    const auto drops=assess(c,combine("and",{
        atom("ge","x"),atom("le","x"),atom("ge","y"),atom("le","y"),atom("ne","x*z^2+y*z+y")}));
    check(drops.at("status")=="contradictory"&&drops.at("coverage")=="complete_trivariate_real",
          "Lifting a nullified polynomial introduced a nonzero sign.");

    const auto repeated=assess(c,combine("and",{
        atom("lt","(z-x-y)^2"),atom("gt","x*y")}));
    check(repeated.at("status")=="contradictory"&&repeated.at("coverage")=="complete_trivariate_real",
          "A repeated quadratic root changed the polynomial's sign across its section.");

    const auto guarded=assess(c,combine("and",{
        atom("ge","x*z+y"),atom("le","x*z+y"),atom("eq","(x*z+y)/(x*z+y)-1")}));
    check(guarded.at("status")=="contradictory"&&guarded.at("coverage")=="complete_trivariate_real"&&
          guarded.at("undefined_cells").get<int>()>0,
          "Exact projection lost a cancelled source pole in a coupled fibre.");
}
#endif

void verifiesIndependentNonlinearBlocks() {
    ScalarContext c;
    const auto result=assess(c,combine("and",{
        atom("gt","x^2-2"),atom("gt","x"),atom("eq","y^2-3"),atom("gt","y"),
        combine("or",{atom("gt","z^2-1"),atom("lt","z+2")})}));
    check(result.at("status")=="feasible"&&result.at("coverage")=="complete_separable_real"&&
          result.at("blocks").size()==3&&result.at("witness").at("kind")=="separable_tuple",
          "Independent nonlinear blocks lost an algebraic witness or Boolean nesting.");
    check(result.at("cell_counts_exact")==true&&result.at("cartesian_cell_count").get<int>()>
          result.at("satisfying_cells").get<int>(),"Factored Cartesian counts were not retained.");
    const auto empty=assess(c,combine("and",{atom("eq","x^2+1"),atom("gt","y*z+y+z")}));
    check(empty.at("status")=="contradictory","An impossible independent block did not exclude its conjunction.");
    const auto coupled=assess(c,combine("and",{atom("gt","x^2-2"),atom("gt","x^3*y^3+z^3")}));
    check(coupled.at("status")=="unknown","A coupled unsupported condition was split or overclaimed.");
}

void confinesTheClaim() {
    ScalarContext c;
    const auto parameter = atom("lt","x^3+y^3+z^3");
    check(assess(c,parameter).at("status")=="unknown","three-variable nonlinear condition was overclaimed");
    check(assess(c,parameter,{{"y","-1/3"},{"z","0"}}).at("status")=="feasible",
          "exact specialization failed to reduce an unbound variable");
    check(assess(c,atom("eq","sin(x)")).at("status")=="unknown","nonrational function was overclaimed");
    check(assess(c,atom("eq","1-1")).at("witness").at("kind")=="closed",
          "closed exact condition received an artificial variable witness");

    ScalarContext small;
    bool limited=false;
    try { (void)assess(small,atom("eq","x^33-1")); }
    catch (const Error& error) { limited=error.status==7; }
    check(limited,"the degree cap was not enforced");
    std::size_t charged=0;
    ScalarContext stopped(false,[&](std::size_t units) {
        if ((charged+=units)>350) throw Error(3,"test cancelled");
    });
    bool cancelled=false;
    try { (void)assess(stopped,atom("eq","x*(1000000000000*x-1)")); }
    catch (const Error& error) { cancelled=error.status==3; }
    check(cancelled,"Sturm search did not propagate cancellation");
}
}

int main() {
    try {
        supportsAlgebraicWitnesses();
        respectsDomainAndLogic();
        assessesDomainAndPropertyPredicates();
        assessesAffineRealRegions();
        assessesAffineDenominatorsAndEvidence();
        assessesOneParameterAlgebraProperties();
        verifiesNonlinearRationalBoxes();
        verifiesUnboundedNonlinearCharts();
#ifdef PENTA_HAVE_FLINT
        classifiesBivariateProjectionAndAlgebraicFibres();
        classifiesCoupledQuadraticFibres();
        eliminatesRealQuantifiersAndJoinsConnectedCells();
        eliminatesTwoQuantifiersInDeclaredOrder();
        projectsConnectedParameterPlanes();
#endif
        verifiesIndependentNonlinearBlocks();
        confinesTheClaim();
        std::cout<<"Verified rational and affine real feasibility, exact witnesses and domain-preserving Boolean composition.\n";
    } catch (const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}

