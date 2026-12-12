#include "symbolic_quadratic_field.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using Json=nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeQuadraticField;

void check(bool okay,const char* message) {
    if(!okay)throw std::runtime_error(message);
}

Json request(Json input,Json d="2",const char* embedding="positive_real") {
    return {{"entries",std::move(input)},{"variables",{"r"}},{"radicand",std::move(d)},{"embedding",embedding}};
}

Json run(const Json& input,const char* operation="quadratic_field") {
    ScalarContext context;
    return executeQuadraticField(context,input,operation).value();
}

template<class Callable> void reject(Callable call,int status) {
    try { call(); }
    catch(const Error& error) {
        check(error.status==status,"Unexpected error status for a rejected quadratic operation.");
        return;
    }
    throw std::runtime_error("An invalid quadratic-field operation was accepted.");
}

void arithmetic() {
    const auto positive=run(request({"1/(1+r)","r*r-2","sqrt(8)+r","(1+r)^(-3)","(-1+r)/(1+r)"}));
    check(positive.at("entries")==Json::array({"-1","1","0","0","0","3","-7","5","3","-2"}),
        "Quadratic arithmetic did not preserve exact rational coordinates.");
    check(positive.at("generator_embedding")=="positive_real"&&positive.at("evidence")=="exact_identity_checked",
        "The exact conversion lost the declared embedding.");
    const auto negative=run(request({"sqrt(8)+r","r*r"},"2","negative_real"));
    check(negative.at("entries")==Json::array({"0","-1","2","0"})&&
        negative.at("embedded_generator")=="-sqrt(2)","The negative embedding changed the meaning of the principal root.");
    const auto imaginary=run(request({"r^2","1/(1+r)","(4+r)*(4-r)"},"-3","negative_imaginary"));
    check(imaginary.at("entries")==Json::array({"-3","0","1/4","-1/4","19","0"})&&
        imaginary.at("embedded_generator")=="-I*sqrt(3)","The imaginary embedding was not represented in exact coordinates.");
    const auto nonsquare=run(request({"(3+r)*(3-r)","sqrt(2/3)/r"},"2/3"));
    check(nonsquare.at("entries")==Json::array({"25/3","0","1","0"}),"A rational irreducible radicand was not supported.");

    reject([] {run(request({"r"},"4"));},1);
    reject([] {run(request({"r"},"0"));},1);
    reject([] {run(request({"r"},0.2));},1);
    reject([] {run(request({"r"},"-1","positive_real"));},1);
    reject([] {run(request({"sqrt(3)"}));},1);
    reject([] {run(request({"(r*r-2)/(r*r-2)"}));},2);
    reject([] {run(request({"r+unknown"}));},1);

    auto conditioned=request({"r"},"2","negative_real");
    ScalarContext context;
    context.condition("positive",context.parse("r"));
    reject([&] {executeQuadraticField(context,conditioned,"quadratic_field");},2);
}

void exactMatrix() {
    auto input=request({"1","r","r","1"});
    input["dimension"]=2;
    input["rhs"]={"1","0"};
    const auto unique=run(input,"quadratic_linsolve");
    check(unique.at("rank")==2&&unique.at("solution_kind")=="unique"&&
        unique.at("entries")==Json::array({"-1","0","0","1"}),"Wrong exact solution over Q(sqrt(2)).");
    input["entries"]={"1","r","r","2"};
    input["rhs"]={"1","r"};
    const auto singular=run(input,"quadratic_linsolve");
    check(singular.at("rank")==1&&singular.at("solution_kind")=="affine_family"&&
        singular.at("kernel").at(0)==Json::array({Json::array({"0","-1"}),Json::array({"1","0"})}),
        "The rank-deficient system did not retain its proven nullspace.");
    input["rhs"]={"1","0"};
    const auto incompatible=run(input,"quadratic_linsolve");
    check(incompatible.at("solution_kind")=="inconsistent"&&!incompatible.contains("entries"),
        "An inconsistent quadratic-field system returned a particular solution.");
}

void exactRectangularMatrix() {
    Json input={{"entries",{0,2,1,3,6,3,0,4,2}},{"matrix_rows",3},{"matrix_columns",3},{"rhs",{2,9,4}}};
    const auto answer=run(input,"exact_matrix");
    check(answer.at("rank")==2&&answer.at("nullity")==1&&answer.at("left_nullity")==1&&
          answer.at("coefficient_domain")=="Q"&&answer.at("solution_kind")=="affine_family",
          "Wrong exact rational rank or consistency classification.");
    check(answer.at("pivot_columns")==Json({1,2})&&
          answer.at("entries")==Json({"1","0","0","0","1","1/2","0","0","0"}),
          "Exact rational RREF did not handle a required pivot row exchange.");
    const auto& matrices=answer.at("matrices");
    check(matrices.at("row_basis").at("entries")==Json({"1","0","0","0","1","1/2"})&&
          matrices.at("column_basis").at("entries")==Json({"0","2","3","6","0","4"})&&
          matrices.at("nullspace").at("entries")==Json({"0","-1/2","1"})&&
          matrices.at("left_nullspace").at("entries")==Json({"-2","0","1"})&&
          matrices.at("particular").at("entries")==Json({"1","1","0"}),
          "Wrong exact rational subspaces or particular solution.");
    input["rhs"]={2,9,3};
    const auto impossible=run(input,"exact_matrix");
    check(impossible.at("solution_kind")=="inconsistent"&&impossible.at("witness_rhs")=="-1"&&
          impossible.at("matrices").at("particular").at("columns")==0&&
          impossible.at("matrices").at("inconsistency_witness").at("entries")==Json({"-2","0","1"}),
          "Inconsistent exact matrix did not return the nonzero residual of a left-null witness.");

    Json zero={{"entries",{0,0,0}},{"matrix_rows",1},{"matrix_columns",3}};
    const auto noRhs=run(zero,"exact_matrix");
    check(noRhs.at("rank")==0&&noRhs.at("solution_kind")=="no_rhs"&&
          noRhs.at("matrices").at("column_basis").at("columns")==0&&
          noRhs.at("matrices").at("nullspace").at("columns")==3,
          "Zero-rank matrix lost its shape or full-dimensional nullspace.");
    Json tall={{"entries",{1,0,0,1,1,1}},{"matrix_rows",3},{"matrix_columns",2},{"rhs",{4,5,9}}};
    check(run(tall,"exact_matrix").at("solution_kind")=="unique","Consistent tall matrix should yield a unique solution.");

    auto field=request({"1","r","0","r","2","0"});
    field["matrix_rows"]=2;
    field["matrix_columns"]=3;
    field["rhs"]={"3","3*r"};
    const auto extension=run(field,"quadratic_matrix");
    check(extension.at("rank")==1&&extension.at("nullity")==2&&extension.at("left_nullity")==1&&
          extension.at("solution_kind")=="affine_family"&&
          extension.at("generator_embedding")=="positive_real"&&
          extension.at("matrices").at("particular").at("entries")==Json({"3","0","0"}),
          "A rectangular quadratic system lost exact cancellation or the declared embedding.");
    field=request({"r","1"},"-1","positive_imaginary");
    field["matrix_rows"]=1;
    field["matrix_columns"]=2;
    field["rhs"]={1};
    const auto imaginary=run(field,"quadratic_matrix");
    check(imaginary.at("rank")==1&&imaginary.at("matrices").at("particular").at("entries").at(0)=="(0)+(-1)*r",
          "The declared imaginary generator inverse should be -r.");
    field["rhs"]={"unknown"};
    reject([&]{run(field,"quadratic_matrix");},1);
    tall["matrix_rows"]=17;
    reject([&]{run(tall,"exact_matrix");},1);
    input["entries"][0]="unbound";
    reject([&]{run(input,"exact_matrix");},1);
    input["entries"][0]="(2^5000)";
    reject([&]{run(input,"exact_matrix");},7);
    std::size_t consumed=0;
    ScalarContext cancelled(false,[&](std::size_t cost){
        consumed+=cost;
        if(consumed>32)throw Error(3,"Cancellation fixture");
    });
    reject([&]{executeQuadraticField(cancelled,zero,"exact_matrix");},3);
}

void exactDimensionlessGroups() {
    Json reynolds={{"entries",{1,1,0,0,-1,-3,1,1,-1,0,-1,0}},{"matrix_rows",3},{"matrix_columns",4}};
    const auto group=run(reynolds,"dimensionless_groups");
    check(group.at("dimension_rank")==3&&group.at("groups")==1&&group.at("base_dimensions")==3&&
          group.at("quantities")==4&&group.at("rows")==4&&group.at("columns")==1&&
          group.at("entries")==Json({"-1","1","1","1"})&&group.at("verification")=="exact_identity_checked",
          "The Reynolds scaling group does not balance the mass, length and time dimensions.");
    Json rational={{"entries",{"2/3","1/3","1/3"}},{"matrix_rows",1},{"matrix_columns",3}};
    const auto normalized=run(rational,"dimensionless_groups");
    check(normalized.at("groups")==2&&normalized.at("entries")==Json({"-1","-1","2","0","0","2"}),
          "Dependent quantities with fractional input dimensions need primitive integer exponents.");
    rational["lattice"]=true;
    const auto lattice=run(rational,"dimensionless_groups");
    check(lattice.at("basis_scope")=="saturated_integer_nullspace"&&lattice.at("groups")==2,
          "The integer dimension kernel did not report its saturated scope.");
    const auto& entries=lattice.at("entries");
    const auto at=[&](std::size_t index){return std::stoi(entries.at(index).get<std::string>());};
    for(std::size_t column=0;column<2;++column)
        check(2*at(column)+at(2+column)+at(4+column)==0,"An integer kernel vector failed the original dimension equation.");
    check(std::abs(at(0)*at(3)-at(1)*at(2))==1,
          "The tested integer kernel basis has index greater than one.");
    Json independent={{"entries",{1,0,0,1}},{"matrix_rows",2},{"matrix_columns",2}};
    const auto noGroups=run(independent,"dimensionless_groups");
    check(noGroups.at("groups")==0&&noGroups.at("rows")==2&&noGroups.at("columns")==0&&noGroups.at("entries").empty(),
          "Independent quantities should report a correctly shaped empty basis.");
    Json dimensionless={{"entries",{0,0}},{"matrix_rows",1},{"matrix_columns",2}};
    check(run(dimensionless,"dimensionless_groups").at("entries")==Json({"1","0","0","1"}),
          "Already-dimensionless quantities should give independent exponent unit vectors.");
    dimensionless["rhs"]={1};
    reject([&]{run(dimensionless,"dimensionless_groups");},1);
    reynolds["entries"][0]="sqrt(2)";
    reject([&]{run(reynolds,"dimensionless_groups");},1);
}

void commonLyapunovCertificates() {
    Json input={{"entries",{-2,1,0,-2,-1,0,1,-1}},{"matrix_rows",4},{"matrix_columns",2},
        {"metric",{1,0,0,1}},{"rate","1/4"}};
    const auto proof=run(input,"common_linear_lyapunov");
    check(proof.at("outcome")=="common_certificate_verified"&&proof.at("verified_vertices")==2&&
          proof.at("decrease_matrices").size()==2,"Common metric missed a verified affine vertex bound");
    input["rate"]=1;
    const auto rejected=run(input,"common_linear_lyapunov");
    check(rejected.at("outcome")=="witness_rejected"&&rejected.at("failure_vertex")==2,
          "A rate with an indefinite transformed symmetric part was certified");
    input.erase("metric");
    input["rate"]=0;
    check(run(input,"common_linear_lyapunov").at("outcome")=="common_certificate_verified",
          "Automatic search missed the identity certificate");
    input["entries"][7]=2;
    check(run(input,"common_linear_lyapunov").at("outcome")=="no_certificate_found",
          "Candidate failure was classified as a certificate");
}

void dimensionlessSearch() {
    Json data{{"entries",{"1","1","2","-1","0","-1"}},{"matrix_rows",2},{"matrix_columns",3},
        {"candidate_rows",4},{"candidates",{"1","2","1/10","2","3","3/10","1","3","1/10","3","4","2/5"}}};
    const auto reduced=run(data,"reduce_dimensionless_search");
    check(reduced.at("class_count")==2&&reduced.at("discarded_count")==2&&reduced.at("groups")==1&&
          reduced.at("entries")==Json({"1","1","1","1","2","3","2","3"}),
          "Equal Reynolds numbers did not reduce to stable representatives.");
    const auto group=reduced.at("group_values").at("entries");
    check(group==Json({"20","30"})||group==Json({"1/20","1/30"}),
          "Exact signature values did not match the Reynolds number or its reciprocal.");
    check(reduced.at("group_exponents").at("rows")==3&&reduced.at("basis_scope")=="saturated_integer_nullspace",
          "The exact dimension exponent certificate was lost.");
    data["candidates"][3]="0";
    reject([&]{run(data,"reduce_dimensionless_search");},1);
    data["candidates"][3]="-1";
    reject([&]{run(data,"reduce_dimensionless_search");},1);

    Json scalar{{"entries",{"0"}},{"matrix_rows",1},{"matrix_columns",1},{"candidate_rows",3},
        {"candidates",{"2^100","2^100+1","2^100"}}};
    const auto dimensionless=run(scalar,"reduce_dimensionless_search");
    check(dimensionless.at("class_count")==2&&dimensionless.at("entries")==Json({"1","1","2","2","1","1"}),
          "Distinct dimensionless rational inputs were merged through numerical rounding.");
    scalar["entries"]={"1"};
    const auto noGroup=run(scalar,"reduce_dimensionless_search");
    check(noGroup.at("groups")==0&&noGroup.at("class_count")==1&&
          noGroup.at("entries")==Json({"1","1","1","1","1","1"})&&
          noGroup.at("group_values").at("columns")==0,
          "Candidates with no dimensionless coordinates should share one empty signature.");

    const Json excessive{{"entries",{"1","129"}},{"matrix_rows",1},{"matrix_columns",2},
        {"candidate_rows",1},{"candidates",{"1","2"}}};
    reject([&]{run(excessive,"reduce_dimensionless_search");},7);
}

void anchoredDimensionScales() {
    Json data={{"entries",{1,1,0,0,0,-1,1,-1}},{"matrix_rows",2},{"matrix_columns",4},
               {"anchors",{1,2}},{"anchor_scales",{3,2}}};
    const auto scales=run(data,"dimension_scales");
    check(scales.at("outcome")=="exact_rational_scales"&&scales.at("dimension_rank")==2&&
          scales.at("entries")==Json({"3","2","3/2","2/3"})&&
          scales.at("reciprocal_scales").at("entries")==Json({"1/3","1/2","2/3","3/2"})&&
          scales.at("anchor_exponents").at("entries")==Json({"1","0","1","-1","0","1","-1","1"}),
          "Length and speed anchors did not give exact reversible physical scales.");

    Json joint={{"entries",{1,0,"1/2",0,1,"1/2"}},{"matrix_rows",2},{"matrix_columns",3},
                {"anchors",{1,2}},{"anchor_scales",{2,8}}};
    check(run(joint,"dimension_scales").at("entries")==Json({"2","8","4"}),
          "Combined rational scale powers failed to cancel individual irrational roots.");

    Json cube={{"entries",{3,1}},{"matrix_rows",1},{"matrix_columns",2},
               {"anchors",{1}},{"anchor_scales",{"64/27"}}};
    check(run(cube,"dimension_scales").at("entries")==Json({"64/27","4/3"}),
          "The exact rational cubic root did not preserve numerator and denominator.");
    cube["anchor_scales"]={2};
    const auto irrational=run(cube,"dimension_scales");
    check(irrational.at("outcome")=="irrational_scale_required"&&irrational.at("problem_column")==2&&
          irrational.at("radicand")=="2"&&irrational.at("root_degree")==3&&
          irrational.at("anchor_exponents").at("entries")==Json({"1","1/3"})&&!irrational.contains("entries"),
          "An irrational anchor-derived scale was substituted as an approximate rational.");

    data["anchors"]={1,1};
    reject([&]{run(data,"dimension_scales");},1);
    data["anchors"]={1};
    data["anchor_scales"]={3};
    reject([&]{run(data,"dimension_scales");},1);
    data["anchor_scales"]={0};
    reject([&]{run(data,"dimension_scales");},1);
}

void uncertainScaleSelection() {
    using penta::symbolic::core::quadratic_field::Rational;
    const Json data={{"entries",{1,1,0,0,0,-1,1,-1}},{"matrix_rows",2},{"matrix_columns",4},
        {"anchors",{1,2}},{"anchor_lower",{2,1}},{"anchor_upper",{3,4}}};
    const auto scales=run(data,"dimension_scales");
    check(scales.at("outcome")=="certified_scale_bounds"&&scales.at("anchor_mode")=="interval_box"&&
          scales.at("entries")==Json({"2","3","1","4","1/2","3","1/3","2"})&&
          scales.at("reciprocal_scales").at("entries")==Json({"1/3","1/2","1/4","1","1/3","2","1/2","3"}),
          "Monomial interval extrema did not use the correct corner for each exponent sign.");

    Json fractional={{"entries",{2,1,-1,0}},{"matrix_rows",1},{"matrix_columns",4},
        {"anchors",{1}},{"anchor_lower",{2}},{"anchor_upper",{3}},{"root_bits",40}};
    const auto irrational=run(fractional,"dimension_scales");
    const auto& entries=irrational.at("entries");
    const Rational lo(entries[2].get<std::string>()),hi(entries[3].get<std::string>());
    const Rational small(entries[4].get<std::string>()),large(entries[5].get<std::string>());
    const Rational error=Rational(1)/(boost::multiprecision::cpp_int(1)<<39);
    check(lo*lo<2&&hi*hi>3&&Rational(2)-lo*lo<error*2&&hi*hi-3<error*2&&
          small*small<Rational(1)/3&&large*large>Rational(1)/2&&entries[6]=="1"&&entries[7]=="1",
          "An irrational root or reciprocal escaped the exact directed bounds.");
    check(irrational.at("power_certificates").at(2).at("degree")==2&&
          irrational.at("power_certificates").at(2).at("minimum_radicand")=="1/3",
          "The root certificate omitted the extremizing inverse radicand.");

    const Rational tinyRadicand=Rational(2)/(boost::multiprecision::cpp_int(1)<<300);
    fractional["anchor_lower"]={tinyRadicand.str()};
    fractional["anchor_upper"]={tinyRadicand.str()};
    const auto tiny=run(fractional,"dimension_scales");
    const Rational tinyLower(tiny.at("entries")[2].get<std::string>()),tinyUpper(tiny.at("entries")[3].get<std::string>());
    check(tinyLower>0&&tinyLower*tinyLower<Rational(2)/(boost::multiprecision::cpp_int(1)<<300)&&
          (tinyUpper-tinyLower)/tinyLower<Rational(1)/(boost::multiprecision::cpp_int(1)<<39),
          "Relative dyadic root scale must preserve positive tiny bounds and their reciprocals.");
    const Json shared={{"entries",Json::array({1,0,1,0,1,-1})},
        {"matrix_rows",2},{"matrix_columns",3},{"anchors",Json::array({1,2})},
        {"anchor_lower",Json::array({2})},{"anchor_upper",Json::array({3})},
        {"anchor_dependence",Json::array({1,2})},{"dependence_columns",1}};
    const auto correlated=run(shared,"dimension_scales");
    check(correlated.at("anchor_mode")=="shared_monomial_box"&&
          correlated.at("entries")==Json::array({"2","3","4","9","1/3","1/2"})&&
          correlated.at("latent_exponents").at("entries")==Json::array({"1","2","-1"}),
          "Shared uncertainty was replaced by an independent Cartesian anchor box");
    auto cancelling=shared;
    cancelling["anchor_dependence"]=Json::array({1,1});
    const auto cancelled=run(cancelling,"dimension_scales");
    check(cancelled.at("entries").at(4)=="1"&&cancelled.at("entries").at(5)=="1",
          "Perfectly shared anchor uncertainty did not cancel in a ratio");
    auto bad=shared;
    bad["dependence_columns"]=2;
    reject([&]{run(bad,"dimension_scales");},1);
    bad=shared;
    bad["anchor_dependence"]=Json::array({"p/p","2"});
    reject([&]{run(bad,"dimension_scales");},1);
    bad=shared;
    bad["anchor_lower"]=Json::array({0});
    reject([&]{run(bad,"dimension_scales");},1);
    auto invalid=data;
    invalid["anchor_upper"]={1,4};
    reject([&]{run(invalid,"dimension_scales");},1);
    invalid=data;
    invalid["anchor_lower"]={0,1};
    reject([&]{run(invalid,"dimension_scales");},1);
    invalid=data;
    invalid["anchor_scales"]={2,1};
    reject([&]{run(invalid,"dimension_scales");},1);
    invalid=data;
    invalid.erase("anchor_upper");
    reject([&]{run(invalid,"dimension_scales");},1);
    invalid=data;
    invalid["root_bits"]=100;
    reject([&]{run(invalid,"dimension_scales");},1);
}

void exactMatrixEquations() {
    const Json rectangular={{"matrix_rows",2},{"matrix_columns",2},{"right_order",3},
        {"entries",{1,2,0,3}},{"right",{-2,1,0,0,0,2,0,0,4}},{"target",{7,13,31,4,19,52}}};
    const auto unique=run(rectangular,"sylvester");
    check(unique["solution_kind"]=="unique"&&unique["operator_rank"]==6&&unique["free_count"]==0&&
          unique["rows"]==2&&unique["columns"]==3&&unique["entries"]==Json({"1","2","3","4","5","6"}),
          "The exact rectangular Sylvester solve transposed or reshaped its operands incorrectly.");
    auto resonant=Json{{"matrix_rows",2},{"matrix_columns",2},{"right_order",1},
                       {"entries",{1,0,0,2}},{"right",{-1}},{"target",{0,3}}};
    const auto affine=run(resonant,"sylvester");
    check(affine["solution_kind"]=="affine_family"&&affine["operator_rank"]==1&&affine["free_count"]==1&&
          affine["entries"]==Json({"0","3"})&&affine["directions"]["entries"]==Json({"1","0"}),
          "Singular consistent Sylvester solve lost the verified free direction.");
    resonant["target"]={1,3};
    const auto inconsistent=run(resonant,"sylvester");
    check(inconsistent["solution_kind"]=="inconsistent"&&!inconsistent.contains("entries")&&
          inconsistent["inconsistency_witness"]["entries"]==Json({"1","0"})&&
          inconsistent["witness_pairing"]=="1","A contradictory Sylvester equation lost its exact witness.");
    resonant["target"]={"x/x",3};
    reject([&]{(void)run(resonant,"sylvester");},1);

    const Json model={{"matrix_rows",2},{"matrix_columns",2},{"control_count",1},
        {"entries",{0,1,-1,-1}},{"control",{0,1}},{"weight",{0,0,0,"5/2"}},
        {"control_weight",{2}},{"candidate",{1,0,0,1}}};
    const auto stable=run(model,"verify_continuous_riccati");
    check(stable["outcome"]=="stabilizing_solution"&&stable["solution_verified"]==1&&
          stable["stability"]=="hurwitz_certified"&&stable["entries"]==Json({"0","0","0","0"})&&
          stable["gain"]["entries"]==Json({"0","1/2"})&&
          stable["closed_loop"]["entries"]==Json({"0","1","-1","-3/2"})&&stable.contains("lyapunov"),
          "The verified Riccati matrix did not retain its exact residual, feedback and stability evidence.");
    Json scalar={{"matrix_rows",1},{"matrix_columns",1},{"control_count",1},
        {"entries",{0}},{"control",{1}},{"weight",{4}},{"control_weight",{1}},{"candidate",{-2}}};
    const auto unstable=run(scalar,"verify_continuous_riccati");
    check(unstable["outcome"]=="nonstabilizing_solution"&&unstable["solution_verified"]==1&&
          unstable["stability"]=="not_hurwitz"&&!unstable.contains("lyapunov"),
          "A valid negative Riccati branch was treated as feedback stabilizing.");
    scalar["candidate"]={1};
    const auto falseCandidate=run(scalar,"verify_continuous_riccati");
    check(falseCandidate["outcome"]=="residual_nonzero"&&falseCandidate["solution_verified"]==0&&
          falseCandidate["stability"]=="not_checked"&&falseCandidate["entries"]==Json({"3"}),
          "An incorrect Riccati candidate was accepted or passed to the stability test.");
    scalar["control_weight"]={-1};
    reject([&]{(void)run(scalar,"verify_continuous_riccati");},1);
    auto nonsymmetric=model;
    nonsymmetric["candidate"]={1,1,0,1};
    reject([&]{(void)run(nonsymmetric,"verify_continuous_riccati");},1);
}

void exactStateSpace() {
    Json model={{"matrix_rows",2},{"matrix_columns",2},{"input_count",1},{"output_count",1},
        {"entries",{-1,1,0,-2}},{"input_matrix",{0,1}},{"output_matrix",{1,0}},
        {"feedthrough",{"1/2"}},{"frequency","1"}};
    const auto stable=run(model,"linear_state_space");
    check(stable["minimal"]==1&&stable["controllability_rank"]==2&&stable["observability_rank"]==2&&
          stable["entries"]==Json({"0","1","1","-2"})&&
          stable["observability_matrix"]["entries"]==Json({"1","0","-1","1"}),
          "The exact state-space rank matrices were transposed or misclassified.");
    check(stable["stability"]=="hurwitz_certified"&&stable["gramian_status"]=="verified_infinite_horizon"&&
          stable["controllability_gramian"]["entries"]==Json({"1/12","1/12","1/12","1/4"})&&
          stable["observability_gramian"]["entries"]==Json({"1/2","1/6","1/6","1/12"}),
          "The exact Gramians did not satisfy both orientation-specific equations.");
    check(stable["frequency_status"]=="verified_frequency_response"&&
          stable["frequency_real"]["entries"]==Json({"3/5"})&&
          stable["frequency_imaginary"]["entries"]==Json({"-3/10"}),
          "Complex resolvent or real feedthrough has the wrong sign or value.");

    model["entries"]={-1,0,0,-2};
    model["input_matrix"]={1,0};
    model["output_matrix"]={0,1};
    model.erase("feedthrough");
    const auto nonminimal=run(model,"linear_state_space");
    check(nonminimal["minimal"]==0&&nonminimal["controllability_rank"]==1&&nonminimal["observability_rank"]==1&&
          nonminimal["controllability_gramian"]["entries"]==Json({"1/2","0","0","0"})&&
          nonminimal["observability_gramian"]["entries"]==Json({"0","0","0","1/4"}),
          "A stable nonminimal system lost its singular positive-semidefinite Gramians.");

    model["entries"]={0,-1,1,0};
    const auto singular=run(model,"linear_state_space");
    check(singular["stability"]=="not_hurwitz"&&singular["frequency_status"]=="resolvent_singular"&&
          !singular.contains("frequency_real")&&!singular.contains("controllability_gramian"),
          "A singular resolvent returned a fictitious frequency response or Gramian.");
    model["frequency"]="0";
    const auto finiteAtZero=run(model,"linear_state_space");
    check(finiteAtZero["stability"]=="not_hurwitz"&&finiteAtZero["frequency_status"]=="verified_frequency_response",
          "A valid point resolvent was incorrectly tied to Hurwitz stability.");
    model["frequency"]="sqrt(2)";
    reject([&]{(void)run(model,"linear_state_space");},1);

    const Json mimo={{"matrix_rows",1},{"matrix_columns",1},{"input_count",2},{"output_count",2},
        {"entries",{-2}},{"input_matrix",{1,2}},{"output_matrix",{3,4}},{"frequency","0"}};
    const auto multiple=run(mimo,"linear_state_space");
    check(multiple["input_count"]==2&&multiple["output_count"]==2&&
          multiple["frequency_real"]["entries"]==Json({"3/2","3","2","4"}),
          "Multi-input multi-output frequency layout transposed a channel.");
}

void exactStrictConvexQp() {
    Json model={{"matrix_rows",2},{"matrix_columns",2},{"entries",{2,1,1,2}},{"linear",{-4,-4}},
        {"inequality_count",3},{"inequalities",{1,0,2,0,0,1}},{"bounds",{1,2,2}}};
    const auto optimum=run(model,"strict_convex_qp");
    check(optimum["outcome"]=="unique_optimum"&&optimum["kkt_verified"]==1&&
          optimum["entries"]==Json({"1","3/2"})&&optimum["objective"]=="-21/4"&&
          optimum["multipliers"]["entries"]==Json({"1/2","0","0"})&&
          optimum["slacks"]["entries"]==Json({"0","0","1/2"})&&
          optimum["stationarity_residual"]["entries"]==Json({"0","0"})&&
          optimum["working_set"]==Json({1})&&optimum["tight_indices"]==Json({1,2}),
          "Exact QP lost the projected optimum, redundant tight rows, or its KKT certificate.");
    model["max_candidates"]=1;
    const auto budget=run(model,"strict_convex_qp");
    check(budget["outcome"]=="candidate_limit"&&budget["tested_candidates"]==1&&
          budget["search_complete"]==0&&!budget.contains("entries"),
          "The candidate budget was reported as exhaustion or an optimum.");

    const Json corner={{"matrix_rows",2},{"matrix_columns",2},{"entries",{2,0,0,2}},{"linear",{-6,-8}},
        {"inequality_count",2},{"inequalities",{1,0,0,1}},{"bounds",{1,1}}};
    const auto vertex=run(corner,"strict_convex_qp");
    check(vertex["entries"]==Json({"1","1"})&&vertex["multipliers"]["entries"]==Json({"4","6"})&&
          vertex["working_set"]==Json({1,2}),"Two independent active inequalities did not recover their exact multipliers.");

    Json one={{"matrix_rows",1},{"matrix_columns",1},{"entries",{2}},{"linear",{-6}}};
    const auto unconstrained=run(one,"strict_convex_qp");
    check(unconstrained["entries"]==Json({"3"})&&unconstrained["objective"]=="-9"&&
          unconstrained["multipliers"]["rows"]==0&&unconstrained["tested_candidates"]==1,
          "The unconstrained QP is missing its empty dual certificate.");
    one["inequality_count"]=2;
    one["inequalities"]={1,-1};
    one["bounds"]={0,-1};
    const auto exhausted=run(one,"strict_convex_qp");
    check(exhausted["outcome"]=="no_kkt_witness"&&exhausted["search_complete"]==1&&
          exhausted["kkt_verified"]==0&&!exhausted.contains("entries"),
          "Contradictory constraints produced an unsupported optimum or infeasibility verdict.");
    one["entries"]={0};
    reject([&]{(void)run(one,"strict_convex_qp");},1);
    model["entries"]={2,1,0,2};
    reject([&]{(void)run(model,"strict_convex_qp");},1);
}

void exactAffineSdpWitnesses() {
    Json model={{"matrix_rows",4},{"matrix_columns",2},{"variable_count",1},
        {"entries",{0,1,1,0,1,0,0,1}},{"objective",{1}},{"primal",{1}},
        {"dual",{"1/2","-1/2","-1/2","1/2"}}};
    const auto optimum=run(model,"verify_affine_sdp");
    check(optimum["outcome"]=="verified_optimum"&&optimum["complementary"]==1&&
          optimum["primal_minors_checked"]==3&&optimum["dual_minors_checked"]==3&&
          optimum["upper_bound"]=="1"&&optimum["lower_bound"]=="1"&&optimum["duality_gap"]=="0"&&
          optimum["complementarity_product"]["entries"]==Json({"0","0","0","0"}),
          "Singular PSD primal and dual witnesses lost their exact optimality certificate.");

    model["primal"]={2};
    const auto bounds=run(model,"verify_affine_sdp");
    check(bounds["outcome"]=="verified_bounds"&&bounds["upper_bound"]=="2"&&
          bounds["lower_bound"]=="1"&&bounds["duality_gap"]=="1"&&bounds["complementary"]==0,
          "Verified nonzero gap was mistaken for exact optimality.");
    model["primal"]={0};
    const auto oneBound=run(model,"verify_affine_sdp");
    check(oneBound["outcome"]=="verified_dual_bound"&&!oneBound.contains("upper_bound")&&
          oneBound["primal_negative_minor"]["indices"]==Json({1,2})&&
          oneBound["primal_negative_minor"]["value"]=="-1",
          "A bad primal minor removed a valid dual lower bound or produced a false upper bound.");

    model["primal"]={1};
    model["dual"]={1,0,0,1};
    const auto wrongAffine=run(model,"verify_affine_sdp");
    check(wrongAffine["outcome"]=="verified_primal_bound"&&wrongAffine["dual_status"]=="affine_residual_nonzero"&&
          wrongAffine["dual_residual"]["entries"]==Json({"1"})&&!wrongAffine.contains("lower_bound"),
          "A PSD dual witness with a nonzero affine residual was admitted.");
    model["dual"]={"1/2",1,1,"1/2"};
    const auto wrongMinor=run(model,"verify_affine_sdp");
    check(wrongMinor["dual_status"]=="not_positive_semidefinite"&&
          wrongMinor["dual_negative_minor"]["value"]=="-3/4",
          "Positive diagonal minors hid a strictly negative larger principal minor.");
    model["dual"]={"1/2",1,0,"1/2"};
    check(run(model,"verify_affine_sdp")["dual_status"]=="not_symmetric",
          "A nonsymmetric dual witness was admitted to a PSD cone.");

    const Json multiple={{"matrix_rows",6},{"matrix_columns",2},{"variable_count",2},
        {"entries",{0,0,0,0,1,0,0,0,0,0,0,1}},{"objective",{1,2}},{"primal",{0,0}},{"dual",{1,0,0,2}}};
    check(run(multiple,"verify_affine_sdp")["outcome"]=="verified_optimum",
          "Several affine objective variables lost their independent coefficient blocks.");
    model["entries"]={0,1,0,0,1,0,0,1};
    reject([&]{(void)run(model,"verify_affine_sdp");},1);
}

void exactLyapunov() {
    Json model={{"entries",{-1,2,0,-3}},{"matrix_rows",2},{"matrix_columns",2}};
    const auto stable=run(model,"linear_lyapunov");
    check(stable["outcome"]=="hurwitz_certified"&&stable["operator_rank"]==3&&
          stable["entries"]==Json({"1/2","1/4","1/4","1/3"}),"wrong exact stable Lyapunov certificate");
    model["entries"]={1,0,0,-2};
    const auto unstable=run(model,"linear_lyapunov");
    check(unstable["outcome"]=="not_hurwitz"&&unstable["entries"][0]=="-1/2","unstable exact system was misclassified");
    model["entries"]={0,0,0,0};
    const auto singular=run(model,"linear_lyapunov");
    check(singular["outcome"]=="not_hurwitz"&&singular["solution_kind"]=="inconsistent"&&
          !singular.contains("entries"),"a singular Lyapunov solve returned a fabricated matrix");
    model["weight"]={1,1,1,1};
    reject([&]{(void)run(model,"linear_lyapunov");},1);
    model["entries"]={-1,0,0,-2};
    model["weight"]={3,1,1,3};
    const auto weighted=run(model,"linear_lyapunov");
    check(weighted["outcome"]=="hurwitz_certified"&&weighted["entries"]==Json({"3/2","1/3","1/3","3/4"}),
          "positive definite custom weight was not used");
}

void exactPolynomial() {
    auto input=request({"x^2-2"});
    input["variables"]={"r","x"};
    input["rhs"]={"x-r"};
    const auto factor=run(input,"quadratic_polydivide");
    check(factor.at("quotient_degree")==1&&factor.at("remainder_degree")==-1&&
        factor.at("entries")==Json::array({"0","1","0","0","1","0","0","0"}),
        "A factor over the declared extension did not reconstruct its input.");
    input["entries"]={"x*x"};
    const auto remainder=run(input,"quadratic_polydivide");
    check(remainder.at("remainder_degree")==0&&remainder.at("entries").at(2)=="2",
        "Wrong nonzero remainder after exact division.");
    input["entries"]={"x^2/(x-r)"};
    reject([&] {run(input,"quadratic_polydivide");},1);
    input["entries"]={"(x-r)/(x-r)"};
    reject([&] {run(input,"quadratic_polydivide");},1);
}
}

int main() {
    try {
        arithmetic();
        exactMatrix();
        exactRectangularMatrix();
        exactDimensionlessGroups();
        dimensionlessSearch();
        anchoredDimensionScales();
        uncertainScaleSelection();
        commonLyapunovCertificates();
        exactLyapunov();
        exactAffineSdpWitnesses();
        exactStrictConvexQp();
        exactStateSpace();
        exactMatrixEquations();
        exactPolynomial();
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
