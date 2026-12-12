#include "symbolic_algebraic_field.hpp"
#include "symbolic_core.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using Json = nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeAlgebraicField;

void require(bool pass, const char* message) {
    if (!pass) throw std::runtime_error(message);
}

Json request(Json entries, Json modulus = Json::array({-1, -1, 0, 1})) {
    return {{"variables", {"a"}}, {"entries", std::move(entries)}, {"modulus", std::move(modulus)}};
}

Json run(const Json& input, std::string_view operation = "algebraic_field") {
    ScalarContext context;
    return executeAlgebraicField(context, input, operation).value();
}

template<class Operation>
void reject(Operation operation, int status) {
    try {
        operation();
    } catch (const Error& error) {
        if (error.status != status) throw std::runtime_error(error.what());
        return;
    }
    throw std::runtime_error("Invalid algebraic field operation was accepted.");
}

void extensionIdealAlgorithms() {
    auto algebraic=request({"x-a*y","y^2-1"},{-2,0,1});
    algebraic.update(Json{{"parameters",{"x","y"}},{"mode","normal_form"},{"query",{"x^2-2","x-1","x^2-2*y^2"}}});
    const auto membership=run(algebraic,"field_ideal");
    require(membership.at("members")==Json::array({true,false,true})&&membership.at("basis_count")==2&&
            membership.at("combination_certificates").size()==2&&membership.at("division_certificates").size()==3,
            "Exact polynomial certificates over Q(sqrt(2)) lost an ideal membership.");
    for(const auto* order:{"grlex","grevlex"}) {
        algebraic["order"]=order;
        require(run(algebraic,"field_ideal").at("members")==membership.at("members"),
                "Changing graded monomial order changed exact ideal membership.");
    }
    algebraic.erase("order");
    algebraic.erase("query");
    algebraic["mode"]="eliminate";
    algebraic["eliminate_count"]=1;
    const auto elimination=run(algebraic,"field_ideal");
    require(elimination.at("variables")==Json::array({"y"})&&elimination.at("basis_count")==1,
            "Coefficient-field lexicographic elimination retained the wrong coordinate.");

    algebraic["mode"]="saturate";
    algebraic["entries"]={"(x-a)*y"};
    algebraic["saturator"]="x-a";
    const auto saturation=run(algebraic,"field_ideal");
    require(saturation.at("entries")==Json::array({"((1))*y"}),
            "A coefficient-field saturation failed to discard the localized component.");

    auto intersection=request({"x-a"},{-2,0,1});
    intersection.update(Json{{"parameters",{"x"}},{"mode","intersection"},{"other",{"x+a"}}});
    const auto intersect=run(intersection,"field_ideal");
    intersection["entries"]=intersect.at("entries");
    intersection["mode"]="normal_form";
    intersection["query"]={"x^2-2","x-a"};
    require(run(intersection,"field_ideal").at("members")==Json::array({true,false}),
            "The number-field intersection did not produce the product of two coprime ideals.");

    auto finite=request({"x-a*y","y^2+y+1"},{1,1,1});
    finite.update(Json{{"prime",2},{"parameters",{"x","y"}},{"mode","normal_form"},{"query",{"x^2+x*y+y^2","x"}}});
    const auto finiteMembership=run(finite,"field_ideal");
    require(finiteMembership.at("members")==Json::array({true,false})&&finiteMembership.at("field_degree")==2,
            "Ideal reduction over GF(4) ignored the extension modulus.");
    auto inNine=request({"x-a"},{1,0,1});
    inNine.update(Json{{"prime",3},{"parameters",{"x"}},{"mode","normal_form"},{"query",{"x^2+1","x-a","x+1"}}});
    require(run(inNine,"field_ideal").at("members")==Json::array({true,true,false}),
            "Finite extension reduction failed in odd characteristic.");
    auto inEight=request({"x^2+a"},{1,1,0,1});
    inEight.update(Json{{"prime",2},{"parameters",{"x"}},{"mode","squarefree"}});
    require(run(inEight,"field_ideal").at("multiplicities")==Json::array({2}),
            "The inverse Frobenius calculation did not handle a cubic extension.");
    finite["mode"]="squarefree";
    finite["parameters"]={"x"};
    finite["entries"]={"x^2+a"};
    const auto inseparable=run(finite,"field_ideal");
    require(inseparable.at("multiplicities")==Json::array({2})&&inseparable.at("rows")==1,
            "Square-free decomposition did not extract the inverse-Frobenius root.");
    finite["mode"]="gcd";
    finite["entries"]={inseparable.at("entries")[0],"x+1+a"};
    require(run(finite,"field_ideal").at("entries")==inseparable.at("entries"),
            "The returned inverse-Frobenius root failed exact reuse.");
    finite["mode"]="factor";
    finite["entries"]={"x^2+x+1"};
    const auto factors=run(finite,"field_ideal");
    require(factors.at("rows")==2&&factors.at("multiplicities")==Json::array({1,1}),
            "Finite-extension factorization did not split a polynomial which is irreducible over the prime field.");
    finite["mode"]="resultant";
    finite["entries"]={"x-a","x+1"};
    require(run(finite,"field_ideal").at("entries")==Json::array({"(1+1*a)"}),
            "The extension-field resultant is not the correct evaluation at the linear root.");
    finite["modulus"]={1,0,1};
    reject([&]{(void)run(finite,"field_ideal");},1);
    finite["modulus"]={1,1,1};
    finite["mode"]="groebner";
    finite["entries"]={"(1/2)*x"};
    reject([&]{(void)run(finite,"field_ideal");},2);
    finite["entries"]={"(x-1)/(x-1)"};
    reject([&]{(void)run(finite,"field_ideal");},1);
}

void algebraicTensor() {
    Json degreeSeventeen=Json::array();
    for(int i=0;i<=17;++i)degreeSeventeen.push_back(i==0?-2:i==17?1:0);
    auto contraction=request({"1*a^16+3", "2*a^16+3", "1*a^16+4", "2*a^16+4", "1*a^16+5", "2*a^16+5", "1*a^16+5", "2*a^16+5", "1*a^16+6", "2*a^16+6", "1*a^16+7", "2*a^16+7"},degreeSeventeen);
    contraction.update(Json{{"shape",{2,3,2}},{"mode","contract"},{"axes",{3,2}},
        {"right",{"1+3*a", "1+5*a", "1+7*a", "2+3*a", "2+5*a", "2+7*a", "1+4*a", "1+6*a", "1+8*a", "2+4*a", "2+6*a", "2+8*a"}},{"right_shape",{3,2,2}},{"right_axes",{3,1}}});
    const auto product=run(contraction,"algebraic_tensor");
    require(product.at("tensor_shape").at("entries")==Json::array({"2","2"})&&
            product.at("columns")==1&&product.at("group_size")==6&&product.at("field_degree")==17,
            "Algebraic tensor contraction returned the wrong shape or group layout.");
    const auto& rows=product.at("coefficients").at("entries");
    const std::array<int,4> constant{96,162,126,192},top{6,12,12,24};
    for(std::size_t i=0;i<constant.size();++i) {
        require(rows.at(17*i)==std::to_string(constant.at(i))&&rows.at(17*i+1)=="176"&&
                rows.at(17*i+16)==std::to_string(top.at(i)),
                "Permuted axes did not preserve the algebraic tensor's column-major order.");
        for(std::size_t j=2;j<16;++j)require(rows.at(17*i+j)=="0","Wrong intermediate field coefficient.");
    }
    // Use the emitted expression as input to another exact field calculation.
    const auto restored=run(request(product.at("entries"),degreeSeventeen));
    require(restored.at("entries")==rows,"Contracted field values were not reusable.");

    auto variance=request({"a","1","a^2","2*a^2"},{-2,0,0,1});
    variance.update(Json{{"shape",{2,2}},{"axes",{1}},{"mode","variance"},{"lower",1},{"upper","3/2"}});
    const auto population=run(variance,"algebraic_tensor");
    require(population.at("coefficients").at("entries")==Json::array({"1/4","-1/2","1/4","0","1/2","0"}),
            "Exact variance disagrees with a hand-derived cubic-field reference.");
    variance["mode"]="sample_variance";
    const auto sample=run(variance,"algebraic_tensor");
    require(sample.at("coefficients").at("entries")==Json::array({"1/2","-1","1/2","0","1","0"}),
            "Exact sample variance used the wrong denominator.");
    variance.erase("lower");
    variance.erase("upper");
    reject([&]{run(variance,"algebraic_tensor");},1);

    variance["mode"]="mean";
    const auto mean=run(variance,"algebraic_tensor");
    require(mean.at("coefficients").at("entries")==Json::array({"1/2","1/2","0","0","0","3/2"}),
            "A column-major exact mean returned incorrect basis coordinates.");
    variance["mode"]="sum";
    variance["axes"]={2,1};
    const auto sum=run(variance,"algebraic_tensor");
    require(sum.at("coefficients").at("entries")==Json::array({"1","1","3"})&&
            sum.at("tensor_shape").at("entries")==Json::array({"1"}),
            "Full exact algebraic sum failed to return a scalar layout.");
    variance["axes"]={1,1};
    reject([&]{run(variance,"algebraic_tensor");},1);
    contraction["right_axes"]={1,3};
    reject([&]{run(contraction,"algebraic_tensor");},1);

    auto pole=request({"1"},{-2,0,0,1});
    pole.update(Json{{"mode","contract"},{"shape",{1}},{"axes",{1}},{"right",{"0/(a^3-2)"}},
        {"right_shape",{1}},{"right_axes",{1}}});
    reject([&]{run(pole,"algebraic_tensor");},2);
}

void arithmetic() {
    auto input = request({"a^3-a-1", "1/a", "a^4", "1/(1+a)", "(1+a)/(a^3)"}, {-2, -2, 0, 2});
    input["lower"] = 1;
    input["upper"] = "3/2";
    const auto result = run(input);
    require(result.at("entries") == Json::array({
        "0", "0", "0", "-1", "0", "1", "0", "1", "1",
        "0", "-1", "1", "1", "0", "0"
    }), "Cubic reduction or inverse returned incorrect power-basis coefficients.");
    require(result.at("field_degree") == 3
        && result.at("modulus") == Json::array({"-1", "-1", "0", "1"})
        && result.at("isolating_interval") == Json::array({"1", "3/2"}),
        "Cubic field normalization or real embedding metadata is incorrect.");

    const auto quartic = run(request({"a^4+a+1", "a^3*(1/a)^3"}, {1, 1, 0, 0, 1}));
    require(quartic.at("entries") == Json::array({"0", "0", "0", "0", "1", "0", "0", "0"})
        && quartic.at("generator_embedding") == "formal",
        "Quartic formal field arithmetic failed.");
}

void complexEmbeddings() {
    auto upper=request({"1/a","a^2"},{1,0,1});
    upper["complex_box"]={"-1/4","1/4","3/4","5/4"};
    const auto i=run(upper);
    require(i.at("generator_embedding")=="isolated_complex"&&i.at("complex_root_index")==1&&
            i.at("isolating_rectangle")==upper.at("complex_box")&&
            i.at("entries")==Json::array({"0","-1","-1","0"}),
            "Complex embedding lost its exact root selector or field arithmetic.");
    auto lower=upper;
    lower["complex_box"]={"-1/4","1/4","-5/4","-3/4"};
    const auto negative=run(lower);
    require(negative.at("complex_root_index")==2&&i.at("entries")==negative.at("entries"),
            "Conjugate embeddings must retain distinct identity and identical power-basis coordinates.");
    for(const auto& box:{Json{"-1","1","-2","2"},Json{"0","1","3/4","5/4"},
                         Json{"-1","1","-1/2","1/2"},Json{"1","0","3/4","5/4"}}) {
        auto bad=upper;
        bad["complex_box"]=box;
        reject([&]{(void)run(bad);},1);
    }
    auto mixed=upper;
    mixed["lower"]=-1;
    mixed["upper"]=1;
    reject([&]{(void)run(mixed);},1);
}

void fieldInvariants() {
    auto input = request({"a", "a^2", "2", "0"}, {1,0,-10,0,1});
    auto result = run(input, "algebraic_invariants");
    require(result.at("entries") == Json::array({"0","1","4","20","1","2","8","16","1","0","0","1"}),
        "Trace, norm or minimal degree was incorrect for a quartic field or a proper subfield.");
    require(result.at("minimal_polynomials").at("entries") ==
        Json::array({"1","0","-10","0","1", "1","-10","1","0","0", "-2","1","0","0","0", "0","1","0","0","0"}),
        "Minimum-degree monic polynomials or coefficient padding were incorrect.");
    require(result.at("characteristic_polynomials").at("entries") ==
        Json::array({"1","0","-10","0","1", "1","-20","102","-20","1", "16","-32","24","-8","1", "0","0","0","0","1"}),
        "The rational multiplication characteristic polynomials were incorrect.");
    result = run(request({"a","-2"}), "algebraic_invariants");
    require(result.at("entries") == Json::array({"0","1","3","-6","-8","1"}),
        "The rational norm did not retain its sign over an odd extension degree.");
}

void highDegreeField() {
    auto modulus=Json::array();
    for(int i=0;i<=32;++i)modulus.push_back(i==0?-2:i==32?1:0);
    auto input=request({"a"});
    input["modulus"]=std::move(modulus);
    const auto result=run(input,"algebraic_invariants");
    require(result.at("field_degree")==32&&result.at("entries")==Json::array({"0","-2","32"}),
        "The trace, norm or minimal degree of the degree-thirty-two Eisenstein field was incorrect.");
    input["entries"]={"a^32","a^31/a^31","a^31/2-1/a"};
    const auto powers=run(input).at("entries");
    require(powers.size()==96&&powers.at(0)=="2"&&powers.at(32)=="1"&&
            std::all_of(powers.begin()+64,powers.end(),[](const auto& term){return term=="0";}),
            "High-degree multiplication, reduction or inversion was not exact.");
}

void fieldTransport() {
    auto input = request({"a", "1/a", "a^2"}, {-2,0,1});
    input["lower"] = 1;
    input["upper"] = "3/2";
    input["target"] = {{"generator","b"}, {"modulus",{1,0,-10,0,1}},
                       {"lower",3}, {"upper","13/4"}, {"image","(b^3-9*b)/2"}};
    const auto supplied = run(input, "algebraic_embed");
    require(supplied.at("embedding_status") == "selected_roots_verified" &&
            supplied.at("entries") == Json::array({"0","-9/2","0","1/2","0","-9/4","0","1/4","2","0","0","0"}),
        "Embedding Q(sqrt(2)) into a degree-four field gave incorrect mapped coordinates.");
    require(supplied.at("generator_image").at("entries") == Json::array({"0","-9/2","0","1/2"}) &&
            supplied.at("target_field").at("isolating_interval") == Json::array({"3","13/4"}),
        "The exact generator image or target embedding identity was lost.");

    auto inferred = input;
    inferred["target"].erase("image");
    const auto automatic = run(inferred, "algebraic_embed");
    require(automatic.at("embedding_method") == "exactly_verified_relation" &&
            automatic.at("entries") == supplied.at("entries"),
        "The bounded embedding search did not recover the exact generator image.");

    auto contrary = input;
    contrary["target"]["image"] = "-(b^3-9*b)/2";
    reject([&] { (void)run(contrary, "algebraic_embed"); }, 2);
    contrary.erase("lower");
    contrary.erase("upper");
    contrary["target"].erase("lower");
    contrary["target"].erase("upper");
    require(run(contrary, "algebraic_embed").at("embedding_status") == "abstract_embedding_verified",
        "A valid abstract embedding was confused with incompatibility of selected roots.");
    contrary["target"]["image"] = "b";
    reject([&] { (void)run(contrary, "algebraic_embed"); }, 2);
    contrary["target"]["image"] = "(b^4-10*b^2+1)/(b^4-10*b^2+1)";
    reject([&] { (void)run(contrary, "algebraic_embed"); }, 1);

    auto complex = request({"a", "1/a"}, {1,0,1});
    complex["complex_box"] = {"-1/4","1/4","3/4","5/4"};
    complex["target"] = {{"generator","b"}, {"modulus",{1,0,1}},
                         {"complex_box",{"-1/4","1/4","-5/4","-3/4"}}, {"image","-b"}};
    require(run(complex, "algebraic_embed").at("entries") == Json::array({"0","-1","0","1"}),
        "The complex transport did not distinguish opposite selected conjugates.");
    complex["target"]["image"] = "b";
    reject([&] { (void)run(complex, "algebraic_embed"); }, 2);

    inferred["modulus"] = {-1,-1,0,1};
    require(run(inferred, "algebraic_embed").at("embedding_status") == "degree_obstruction",
        "A necessary extension-degree obstruction was not reported.");
    inferred["modulus"] = {-2,0,1};
    inferred["target"] = {{"generator","b"}, {"modulus",{-3,0,1}}, {"lower",1}, {"upper",2}};
    const auto obstructed = run(inferred, "algebraic_embed");
    require(obstructed.at("execution")=="completed"&&
            obstructed.at("embedding_status")=="selected_roots_not_contained"&&
            obstructed.at("embedding_method")=="exact_sum_degree_obstruction"&&
            obstructed.at("sum_degree")==4&&!obstructed.contains("entries"),
            "An exact selected-root degree obstruction was not distinguished from an unresolved search.");

    auto formal=request({"a+2","1/a"},{-2,0,1});
    formal["target"]={{"generator","b"},{"modulus",{-6,0,3}}};
    const auto identity=run(formal,"algebraic_embed");
    require(identity.at("embedding_status")=="abstract_embedding_verified"&&
            identity.at("embedding_method")=="identical_moduli"&&
            identity.at("entries")==Json::array({"2","1","0","1/2"}),
            "The isomorphism for identical monic moduli required an unnecessary supplied image.");
}

void fieldCompositum() {
    auto input=request({"a+b","a*b","1/(a+b)","a^2-b^2","(a+b)/(a+b)"},{-2,0,1});
    input["lower"]=1;
    input["upper"]="3/2";
    input["target"]={{"generator","b"},{"modulus",{-3,0,1}},{"lower","3/2"},{"upper",2}};
    const auto joined=run(input,"algebraic_compositum");
    require(joined.at("field_degree")==4&&joined.at("primitive_multiplier")==1&&
            joined.at("modulus").at("entries")==Json::array({"1","0","-10","0","1"})&&
            joined.at("source_image").at("entries")==Json::array({"0","-9/2","0","1/2"})&&
            joined.at("target_image").at("entries")==Json::array({"0","11/2","0","-1/2"}),
            "The biquadratic compositum is missing its exact modulus or generator embeddings.");
    require(joined.at("entries")==Json::array({"0","1","0","0","-5/2","0","1/2","0",
                    "0","10","0","-1","-1","0","0","0","1","0","0","0"})&&
            joined.at("verified_input_conditions").size()==1,
            "Mixed-field arithmetic rounded a coefficient or discarded its original pole.");
    require(joined.at("method")=="linear_gcd_and_exact_root_equality"&&
            joined.at("evidence")=="exact_identity_checked",
            "The compositum did not report its exact identity and root checks.");
    auto roundTrip=request({"a^4-10*a^2+1"},joined.at("modulus").at("entries"));
    roundTrip.update(joined.at("root_selector"));
    require(run(roundTrip).at("entries")==Json::array({"0","0","0","0"}),
            "A generated exact real root selector could not be reused.");

    auto complex=input;
    complex["target"]={{"generator","b"},{"modulus",{1,0,1}},
        {"complex_box",{"-1/4","1/4","3/4","5/4"}}};
    complex["entries"]={"a^2+b^2","1/(a-b)"};
    const auto mixed=run(complex,"algebraic_compositum");
    require(mixed.at("modulus").at("entries")==Json::array({"9","0","-2","0","1"})&&
            mixed.at("entries")==Json::array({"1","0","0","0","0","1/3","0","0"}),
            "The selected real and complex roots did not yield the expected mixed-field arithmetic.");
    auto reload=request({"a^4-2*a^2+9"},mixed.at("modulus").at("entries"));
    reload.update(mixed.at("root_selector"));
    require(run(reload).at("generator_embedding")=="isolated_complex",
            "The generated complex rectangle did not isolate its selected nonreal root.");

    auto opposite=input;
    opposite["target"]={{"generator","b"},{"modulus",{-2,0,1}},{"lower","-3/2"},{"upper",-1}};
    opposite["entries"]={"a+b","a*b"};
    const auto dependent=run(opposite,"algebraic_compositum");
    require(dependent.at("field_degree")==2&&dependent.at("primitive_multiplier")==2&&
            dependent.at("entries")==Json::array({"0","0","-2","0"}),
            "The compositum failed to retry when the first primitive candidate was rational.");
    opposite["entries"]={"(a+b)/(a+b)"};
    reject([&]{run(opposite,"algebraic_compositum");},2);
    opposite["target"].erase("lower");
    opposite["target"].erase("upper");
    reject([&]{run(opposite,"algebraic_compositum");},1);
}

void intervalRankCases() {
    auto input=request({"x^2-a","0","0","y^2-3"},{-2,0,1});
    input.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x","y"}},{"matrix_rows",2},
                      {"matrix_columns",2},{"parameter_intervals",{"1","a","1","2"}}});
    const auto result=run(input,"algebraic_system_cases");
    require(result.at("case_count")==4&&result.at("unresolved_feasibility_count")==0,
            "Separated field-predicate Sturm counts failed on an open parameter box.");
    const auto& last=result.at("cases").back();
    require(last.at("rank")==0&&last.at("feasible_real_axis_root_counts")==Json::array({1,1}),
            "A finite rank-zero locus lost an exact axis root count.");
    auto boundary=request({"x-a"},{-2,0,1});
    boundary.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x"}},{"matrix_rows",1},
                         {"matrix_columns",1},{"parameter_intervals",{"1","a"}}});
    const auto interior=run(boundary,"algebraic_system_cases");
    require(interior.at("case_count")==1&&interior.at("generic_rank")==1,
            "An open endpoint was wrongly counted as an interior rank drop.");
    boundary["point"]={"a"};
    require(run(boundary,"algebraic_system_cases").at("domain_status")=="excluded",
            "A specialized open endpoint was not excluded.");
    auto coupled=request({"x*y-a","x-y"},{-2,0,1});
    coupled.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x","y"}},{"matrix_rows",1},
                        {"matrix_columns",2},{"parameter_intervals",{"1","a","1","2"}}});
    const auto lift=run(coupled,"algebraic_system_cases");
    require(lift.at("unresolved_feasibility_count")==0&&lift.at("cases").back().at("rank")==0&&
            lift.at("cases").back().at("feasibility_evidence")=="exact_embedding_lift",
            "An embedded, genuinely coupled irrational rank locus lost its exact real witness.");
}

void algebraicRankCases() {
    auto input=request({"x-a","0","0","x^2-a"},{-2,0,1});
    input.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x"}},{"matrix_rows",2},
                      {"matrix_columns",2},{"rhs",{"1","0"}}});
    const auto rank=run(input,"algebraic_system_cases");
    require(rank.at("generic_rank")==2&&rank.at("case_count")==3&&rank.at("unresolved_feasibility_count")==0,
        "Exact ordered-field Sturm analysis lost a real algebraic rank case.");
    std::size_t compatibleRoots=0,inconsistentRoots=0;
    for (const auto& branch:rank.at("cases")) {
        if (branch.at("rank")!=1)continue;
        require(branch.at("feasibility_evidence")=="ordered_number_field_sturm",
            "An irrational rank branch lacks its ordered-field real-root proof.");
        const auto rootCount=branch.at("feasible_real_root_count").get<std::size_t>();
        if (branch.at("system")=="consistent")compatibleRoots+=rootCount;
        if (branch.at("system")=="inconsistent")inconsistentRoots+=rootCount;
    }
    require(compatibleRoots==2&&inconsistentRoots==1,
        "The two roots outside the coefficient field or incorrect augmented ranks were dropped.");

    input["point"]={"a"};
    const auto atGenerator=run(input,"algebraic_system_cases");
    require(atGenerator.at("specialized_rank")==1&&atGenerator.at("specialized_system")=="inconsistent",
        "Specializing at an exact algebraic parameter did not recover the inconsistent branch.");
    input["point"]={"1"};
    const auto fullRank=run(input,"algebraic_system_cases");
    require(fullRank.at("specialized_rank")==2&&fullRank.at("specialized_system")=="consistent"
        &&fullRank.at("columns")==1,"An algebraic specialized solve did not return its particular column.");
    auto checked=request({"("+fullRank.at("entries").at(0).get<std::string>()+")+1+a"},{-2,0,1});
    require(run(checked).at("entries")==Json::array({"0","0"}),
        "The specialized particular column did not solve the system exactly.");
    input.erase("point");
    input["lower"]="-3/2";
    input["upper"]=-1;
    const auto negative=run(input,"algebraic_system_cases");
    require(negative.at("case_count")==2&&negative.at("unresolved_feasibility_count")==0,
        "Conjugate real embeddings must give different real rank loci.");

    auto pole=request({"(x-a)/(x-a)"},{-2,0,1});
    pole.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x"}},{"matrix_rows",1},
                     {"matrix_columns",1},{"point",{"a"}}});
    const auto excluded=run(pole,"algebraic_system_cases");
    require(excluded.at("domain_status")=="excluded"&&excluded.at("case_count")==0&&
        excluded.at("input_domain").size()==1,"A source pole disappeared after algebraic cancellation.");

    auto rational=request({"1/(x-a)","0","0","x^2-a"},{-2,0,1});
    rational.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x"}},{"matrix_rows",2},{"matrix_columns",2}});
    const auto guarded=run(rational,"algebraic_system_cases");
    require(guarded.at("case_count")==2&&guarded.at("input_domain").size()==1&&
        guarded.at("cases").back().at("feasible_real_root_count")==2,
        "Row denominator clearing incorrectly changed the real rank-locus domain.");

    auto multivariate=request({"(a^2-2)*x","1","0","y"},{-2,0,1});
    multivariate.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x","y"}},
        {"matrix_rows",2},{"matrix_columns",2},{"rhs",{"1","x"}}});
    const auto conditional=run(multivariate,"algebraic_system_cases");
    require(conditional.at("generic_rank")==1&&conditional.at("case_count")==2,
        "Multivariate rank was inferred before reducing coefficients modulo the number field.");
    multivariate["point"]={"a","a"};
    const auto multivariatePoint=run(multivariate,"algebraic_system_cases");
    require(multivariatePoint.at("specialized_rank")==1&&multivariatePoint.at("specialized_system")=="consistent",
        "An exact multivariate algebraic parameter point did not produce the matching rank chart.");
}

void rankInContainingField() {
    auto input=request({"x-a","0","0","x^2-a"},{-2,0,1});
    input.update(Json{{"lower",1},{"upper","3/2"},{"parameters",{"x"}},
        {"matrix_rows",2},{"matrix_columns",2},{"rhs",{"1","0"}},
        {"parameter_intervals",{"1","a"}},{"point",{"2/b^3"}},
        {"specialization_field",{{"generator","b"},{"modulus",{-2,0,0,0,1}},
            {"lower",1},{"upper","5/4"},{"image","b^2"}}}});
    const auto consistent=run(input,"algebraic_system_cases");
    require(consistent.at("specialized_rank")==1&&consistent.at("specialized_system")=="consistent"&&
        consistent.at("source_field_degree")==2&&consistent.at("specialization_field_degree")==4&&
        consistent.at("specialization_embedding_status")=="selected_roots_verified"&&
        consistent.at("verified_point_conditions").size()==1&&
        consistent.at("specialization_embedding").at("generator_image").at("entries")==
            Json::array({"0","0","1","0"}),
        "The verified containing field did not specialize at the non-base-field point.");
    const auto& branch=consistent.at("cases").front();
    require(branch.at("particular_denominator")=="1"&&branch.at("kernel_free_coordinate_scale")=="1",
        "Specializing into a containing field left scaled solution columns.");
    const auto index=branch.at("particular_column").get<std::size_t>()-1;
    const auto solution=consistent.at("entries").at(index).get<std::string>();
    auto check=request({"("+solution+")*(b-b^2)-1"},{-2,0,0,0,1});
    check["variables"]={"b"};
    require(run(check).at("entries")==Json::array({"0","0","0","0"}),
        "The extension-field particular column did not solve the original system.");

    auto inferred=input;
    inferred["specialization_field"].erase("image");
    require(run(inferred,"algebraic_system_cases").at("specialization_embedding").at("embedding_method")==
                "exactly_verified_relation",
        "A containing field could not infer and verify the source generator image.");
    inferred["specialization_field"]["image"]="-b^2";
    reject([&]{run(inferred,"algebraic_system_cases");},2);

    auto pole=input;
    pole["entries"]={"(x^2-a)/(x^2-a)"};
    pole["matrix_rows"]=pole["matrix_columns"]=1;
    pole.erase("rhs");
    const auto excluded=run(pole,"algebraic_system_cases");
    require(excluded.at("domain_status")=="excluded"&&excluded.at("case_count")==0&&
            excluded.at("input_domain").size()==1,
        "An original source pole was admitted after extending the coefficient field.");
    pole["point_conditions"]={{{"relation","nonzero"},{"expression","b^4-2"}}};
    reject([&]{run(pole,"algebraic_system_cases");},2);

    auto other=input;
    other["specialization_field"]={{"generator","b"},{"modulus",{-3,0,1}},{"lower",1},{"upper",2}};
    const auto obstructed=run(other,"algebraic_system_cases");
    require(obstructed.at("domain_status")=="embedding_unavailable"&&
            obstructed.at("specialization_embedding_status")=="selected_roots_not_contained"&&
            !obstructed.contains("entries"),
        "A non-containing field was used to produce a specialized rank.");
}

void matrix() {
    auto system = request({"a", "1", "a^2", "a"});
    system["matrix_rows"] = 2;
    system["matrix_columns"] = 2;
    system["rhs"] = Json::array({"1", "a"});
    const auto solved = run(system, "algebraic_matrix");
    require(solved.at("rank") == 1 && solved.at("nullity") == 1 && solved.at("left_nullity") == 1
        && solved.at("solution_kind") == "affine_family", "A dependent cubic field system was classified incorrectly.");
    const auto& matrices = solved.at("matrices");
    auto check = run(request({matrices.at("particular").at("entries").front(),
                              matrices.at("nullspace").at("entries").front()}));
    require(check.at("entries") == Json::array({"-1", "0", "1", "1", "0", "-1"}),
        "The cubic field particular solution or right kernel gave incorrect coefficients.");
    system["rhs"] = Json::array({0, 1});
    const auto invalid = run(system, "algebraic_matrix");
    require(invalid.at("solution_kind") == "inconsistent" &&
        invalid.at("matrices").at("inconsistency_witness").at("rows") == 1,
        "The inconsistent system lost its certified witness.");
}

void validation() {
    reject([] { run(request({"a"}, {-1, 0, 1})); }, 1);
    reject([] { run(request({"a"}, {1, -2, 1})); }, 1);
    reject([] { run(request({"a"}, {1, 1, 0})); }, 1);
    reject([] { run(request({"a+b"})); }, 1);
    reject([] { run(request({"1/(a^3-a-1)"})); }, 2);
    reject([] { run(request({"(a^3-a-1)/(a^3-a-1)"})); }, 2);
    auto wrongInterval = request({"a"});
    wrongInterval["lower"] = 0;
    wrongInterval["upper"] = 1;
    reject([&] { run(wrongInterval); }, 1);
    wrongInterval["modulus"] = Json::array({1, -3, 0, 1});
    wrongInterval["lower"] = -3;
    wrongInterval["upper"] = 3;
    reject([&] { run(wrongInterval); }, 1);
    auto positive = request({"a^2+a"});
    positive["lower"] = 1;
    positive["upper"] = 2;
    ScalarContext context;
    context.condition("positive", context.parse("a-13/10"));
    const auto isolated = executeAlgebraicField(context, positive, "algebraic_field").value();
    require(isolated.at("verified_input_conditions").size() == 1, "A proven real-order condition was lost.");
    ScalarContext contrary;
    contrary.condition("positive", contrary.parse("13/10-a"));
    reject([&] { executeAlgebraicField(contrary, positive, "algebraic_field"); }, 2);
}
}

int main() {
    try {
        arithmetic();
        complexEmbeddings();
        fieldInvariants();
        highDegreeField();
        fieldTransport();
        fieldCompositum();
        extensionIdealAlgorithms();
        algebraicTensor();
        algebraicRankCases();
        rankInContainingField();
        intervalRankCases();
        matrix();
        validation();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
