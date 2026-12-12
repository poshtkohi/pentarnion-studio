#include "symbolic_structure.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace penta::symbolic::core;
using Json = nlohmann::json;

namespace {
void check(bool condition, std::string_view detail) {
    if (!condition) throw std::runtime_error(std::string(detail));
}

void term(Json& terms, int a, int b, int output, const char* coefficient) {
    terms.push_back(Json::array({a, b, output, coefficient}));
}

Json quaternionTable() {
    auto table = Json::array();
    for (int a = 0; a < 4; ++a) {
        term(table, 0, a, a, "1");
        if (a == 0) continue;
        term(table, a, 0, a, "1");
        term(table, a, a, 0, "-1");
    }
    term(table, 1, 2, 3, "1");
    term(table, 2, 3, 1, "1");
    term(table, 3, 1, 2, "1");
    term(table, 2, 1, 3, "-1");
    term(table, 3, 2, 1, "-1");
    term(table, 1, 3, 2, "-1");
    return table;
}

Json lieTable() {
    auto table = Json::array();
    term(table, 0, 1, 2, "1");
    term(table, 1, 2, 0, "1");
    term(table, 2, 0, 1, "1");
    term(table, 1, 0, 2, "-1");
    term(table, 2, 1, 0, "-1");
    term(table, 0, 2, 1, "-1");
    return table;
}

Json jordanTable() {
    auto table = Json::array();
    term(table, 0, 0, 0, "1");
    term(table, 1, 1, 1, "1");
    term(table, 2, 2, 0, "1");
    term(table, 2, 2, 1, "1");
    term(table, 0, 2, 2, "1/2");
    term(table, 2, 0, 2, "1/2");
    term(table, 1, 2, 2, "1/2");
    term(table, 2, 1, 2, "1/2");
    return table;
}

Json query(ScalarContext& context, const Json& terms, int n, const char* operation,
           const Json& point = Json()) {
    Json request{{"algebra_id", "test-table"}, {"dimension", n}, {"terms", terms},
                 {"operation_name", operation}};
    if (!point.is_null()) request["point"] = point;
    return executeAlgebraStructure(context, request);
}

void structureAndCertification() {
    ScalarContext context;
    const auto quaternions = quaternionTable();
    const auto quaternionDerivations = query(context, quaternions, 4, "derivations");
    check(quaternionDerivations.at("rows") == 16 && quaternionDerivations.at("columns") == 3,
          "Hamilton quaternions have three linearly independent derivations.");
    check(quaternionDerivations.at("rank") == 13 && quaternionDerivations.at("verification") == "algebraic_certificate_verified",
          "Quaternion derivation rank and residual verification are recorded separately.");
    const auto quaternionCentre = query(context, quaternions, 4, "centre");
    check(quaternionCentre.at("entries") == Json::array({"1", "0", "0", "0"}),
          "The centre of the quaternions is the scalar line.");
    check(query(context, quaternions, 4, "left_nucleus").at("nullity") == 4,
          "The full associative quaternion algebra is in the left nucleus.");
    const auto centralizer = query(context, quaternions, 4, "centralizer", Json::array({0, 1, 0, 0}));
    check(centralizer.at("entries") == Json::array({"1", "0", "0", "1", "0", "0", "0", "0"}),
          "The centralizer of i is the 1,i plane.");
    const auto kernel = query(context, quaternions, 4, "left_kernel", Json::array({0, 1, 0, 0}));
    check(kernel.at("rows") == 4 && kernel.at("columns") == 0 && kernel.at("entries").empty(),
          "An invertible left multiplication has an empty kernel basis with a retained ambient dimension.");

    const auto crossProduct = lieTable();
    const auto lieDerivations = query(context, crossProduct, 3, "derivations");
    check(lieDerivations.at("rows") == 9 && lieDerivations.at("columns") == 3,
          "The nonassociative cross-product algebra has three independent derivations.");
    check(query(context, crossProduct, 3, "centre").at("nullity") == 0,
          "The cross-product algebra has trivial centre.");

    const auto jordan = jordanTable();
    check(query(context, jordan, 3, "commutant").at("nullity") == 3,
          "Every element of this commutative nonassociative Jordan algebra commutes.");
    check(query(context, jordan, 3, "centre").at("entries") == Json::array({"1", "1", "0"}),
          "The centre is strictly smaller than the commutant and contains the nonscalar-first unit.");

    const auto asymmetric = Json::array({Json::array({0, 1, 1, "1"})});
    check(query(context, asymmetric, 2, "left_annihilator").at("entries") == Json::array({"0", "1"}),
          "The left annihilator uses x*A.");
    check(query(context, asymmetric, 2, "right_annihilator").at("entries") == Json::array({"1", "0"}),
          "The right annihilator uses A*x.");
}

void exactDirectionalDerivatives() {
    ScalarContext context;
    const auto quaternionSquare = Json::array({"x*x-y*y-z*z-w*w", "2*x*y", "2*x*z", "2*x*w"});
    const auto variables = Json::array({"x", "y", "z", "w"});
    auto request = Json{{"entries", quaternionSquare}, {"variables", variables},
                        {"direction", Json::array({0, 0, 1, 0})}};
    const auto derivative = executeDirectional(context, request).at("entries");
    const Substitutions atI{{"x", context.integer(0)}, {"y", context.integer(1)},
                            {"z", context.integer(0)}, {"w", context.integer(0)}};
    for (const auto& component : derivative) {
        const auto value = context.substitute(context.parse(component.get<std::string>()), atI);
        check(context.isZero(context.simplify(value)), "The quaternion derivative of p*p at i along j vanishes.");
    }

    request["direction2"] = Json::array({0, 0, 1, 0});
    const auto squareDerivative = executeDirectional(context, request).at("entries");
    check(context.equal(context.parse(squareDerivative[0].get<std::string>()), context.integer(-2)) &&
          squareDerivative[1] == "0" && squareDerivative[2] == "0" && squareDerivative[3] == "0",
          "The second derivative along j,j equals j*j+j*j.");
    request["direction2"] = Json::array({0, 1, 0, 0});
    check(executeDirectional(context, request).at("entries") == Json::array({"0", "0", "0", "0"}),
          "The mixed derivative along i,j equals i*j+j*i.");

    const auto heldDirection = executeDirectional(context, {
        {"entries", {"x*x"}}, {"variables", {"x"}}, {"direction", {"x"}}, {"direction2", {"x"}}
    }).at("entries").at(0).get<std::string>();
    check(context.zero(context.sub(context.parse(heldDirection), context.parse("2*x*x"))) == "proved",
          "Differentiation holds direction values constant with respect to the base point.");
    auto cubic = Json{{"entries", {"x^2*y", "1/x"}}, {"variables", {"x","y"}},
                     {"direction", {"x", "0"}}, {"direction2", {1,0}}, {"direction3", {0,1}}};
    const auto trilinear = executeDirectional(context, cubic).at("entries");
    check(context.zero(context.sub(context.parse(trilinear[0].get<std::string>()),
                                   context.parse("2*x"))) == "proved" &&
          trilinear[1] == "0",
          "The third derivative holds all directions fixed and respects output order.");
    check(!context.conditions().empty(), "A third contraction must preserve evaluated source guards.");

    ScalarContext dense;
    const auto tensor = executeDirectional(dense, {
        {"entries", {"x^2*y", "x*y^2"}}, {"variables", {"x","y"}}, {"tensor_order", 3}
    });
    check(tensor.at("rows") == 2 && tensor.at("columns") == 8 &&
          tensor.at("differential_order") == 3 &&
          tensor.at("entries") == Json::array({"0","2","2","0","2","0","0","0",
                                               "0","0","0","2","0","2","2","0"}),
          "The dense third differential flattens ordered coordinate indices within each row.");
    ScalarContext high;
    const auto six=executeDirectional(high,{{"variables",{"x","y"}},{"entries",{"x^4*y^2"}},
        {"direction",{"x","0"}},{"direction2",{1,0}},{"direction3",{1,0}},
        {"direction4",{1,0}},{"direction5",{0,1}},{"direction6",{0,1}}});
    check(high.isZero(high.expand(high.sub(high.parse(six.at("entries").at(0).get<std::string>()),high.parse("48*x")))),
          "Sixth-order contraction must keep symbolic direction weights fixed.");
    const auto sixthTensor=executeDirectional(high,{{"variables",{"x","y"}},{"entries",{"x^4*y^2"}},{"tensor_order",6}});
    check(sixthTensor["columns"]==64&&std::count(sixthTensor["entries"].begin(),sixthTensor["entries"].end(),Json("48"))==15,
          "The sixth differential tensor must retain every ordered coordinate partial exactly.");
    const auto selected=executeDirectional(high,{{"variables",{"x","y"}},{"entries",{"x^10*y^6"}},
        {"tensor_order",16},{"tensor_indices",{{10,6},{9,7}}}});
    check(selected.at("columns")==2&&selected.at("entries")==Json::array({"2612736000","0"}),
          "Selected partials must retain exact values and requested order.");
    auto grouped=Json::array();
    for(int i=0;i<48;++i)grouped.push_back({i==0?"x":"1","0"});
    const auto highContraction=executeDirectional(high,{{"variables",{"x","y"}},{"entries",{"x^48"}},
        {"directions",std::move(grouped)}});
    auto expected=high.integer(1);
    for(int i=2;i<=48;++i)expected=high.mul(expected,high.integer(i));
    expected=high.mul(expected,high.variable("x"));
    check(highContraction.at("differential_order")==48&&high.equal(
          high.parse(highContraction.at("entries").front().get<std::string>()),expected),
          "Grouped high-order contractions changed held symbolic weights.");
    const auto symmetric=executeDirectional(high,{{"variables",{"x","y"}},{"entries",{"x^128*y^2"}},
        {"tensor_order",130},{"symmetric_tensor",true}});
    const auto compressed=executeDirectional(high,{{"variables",{"x","y"}},{"entries",{"x^128*y^2"}},
        {"directions",Json::array({Json::array({"x","0"}),Json::array({"0","1"})})},
        {"direction_repeats",{128,2}}});
    auto exact=high.integer(2);
    for(int i=2;i<=128;++i)exact=high.mul(exact,high.integer(i));
    check(symmetric.at("columns")==131&&symmetric.at("symmetric_indices")[2]==Json::array({128,2})&&
          high.equal(high.parse(symmetric.at("entries")[2].get<std::string>()),exact),
          "The compact symmetric derivative did not preserve the column indices.");
    const auto heldCompressed=high.mul(exact,high.pow(high.variable("x"),128));
    check(compressed.at("differential_order")==130&&
          high.equal(high.parse(compressed.at("entries")[0].get<std::string>()),heldCompressed),
          "Compressed direction repetitions differentiated a frozen symbol.");
    bool badRepeat=false;
    try {
        (void)executeDirectional(high,{{"variables",{"x"}},{"entries",{"x"}},
            {"directions",{{1}}},{"direction_repeats",{257}}});
    } catch(const Error& error) { badRepeat=error.status==1; }
    check(badRepeat,"A compressed direction request exceeded 256 total derivatives.");

    Json repeated={{"variables",{"x","y"}},{"entries",{"x^16"}}};
    repeated["direction"]={"x","0"};
    for(int index=2;index<=16;++index)repeated["direction"+std::to_string(index)]={1,0};
    const auto sixteen=executeDirectional(high,repeated).at("entries").front().get<std::string>();
    check(high.isZero(high.sub(high.parse(sixteen),high.parse("20922789888000*x"))),
          "A sixteenth order contraction failed to keep its coordinate-dependent first weight fixed.");
    bool badIndex=false;
    try {
        (void)executeDirectional(high,{{"variables",{"x","y"}},{"entries",{"x^10*y^6"}},
            {"tensor_order",16},{"tensor_indices",{{9,6}}}});
    } catch(const Error& e) { badIndex=e.status==1; }
    check(badIndex,"Multi-index rows must sum to the requested order.");

    const auto hessian = executeDirectional(dense, {
        {"entries", {"x^2+3*x*y+2*y^2"}}, {"variables", {"x","y"}}, {"tensor_order", 2}
    });
    check(hessian.at("entries") == Json::array({"2", "3", "3", "4"}),
          "The second differential contains all ordered Hessian coefficients.");

    bool approximateRejected = false;
    try {
        ScalarContext approximate;
        (void)executeDirectional(approximate, {
            {"entries", {"approx(0.5)*x^3"}}, {"variables", {"x"}}, {"tensor_order", 3}
        });
    } catch (const Error& error) { approximateRejected = error.status == 1; }
    check(approximateRejected, "An approximate coefficient cannot be certified as an exact differential.");

    bool largeRejected = false;
    try {
        ScalarContext large;
        auto many = Json::array();
        for (int j = 0; j < 17; ++j) many.push_back("x" + std::to_string(j));
        (void)executeDirectional(large, {{"entries", {"1"}}, {"variables", many}, {"tensor_order", 3}});
    } catch (const Error& error) { largeRejected = error.status == 7; }
    check(largeRejected, "The output work bound applies before allocating large differential tensors.");

}

void exactLociAndAutomorphisms() {
    ScalarContext context;
    const auto quaternions = quaternionTable();
    const auto idempotents = query(context, quaternions, 4, "idempotent_equations",
                                  Json::array({"a", "b", "c", "d"}));
    const auto equations = idempotents.at("entries");
    const Substitutions one{{"a",context.integer(1)}, {"b",context.integer(0)},
                            {"c",context.integer(0)}, {"d",context.integer(0)}};
    for (const auto& equation : equations)
        check(context.zero(context.substitute(context.parse(equation.get<std::string>()), one)) == "proved",
              "The quaternion unit satisfies the generic idempotent equations.");
    const auto notIdempotent = query(context, quaternions, 4, "idempotent_equations", Json::array({0,1,0,0}));
    check(context.sign(context.parse(notIdempotent.at("entries").at(0).get<std::string>())) == -1,
          "The first coordinate of i*i-i supplies a nonzero idempotent residual.");

    const auto dual = Json::array({Json::array({0,0,0,"1"}), Json::array({0,1,1,"1"}),
                                   Json::array({1,0,1,"1"})});
    const auto squareZero = query(context, dual, 2, "square_zero_equations", Json::array({0,1}));
    check(squareZero.at("entries") == Json::array({"0","0"}), "The dual infinitesimal squares to zero.");
    const auto singular = query(context, dual, 2, "singular_left_equation", Json::array({"x","y"}));
    check(context.zero(context.sub(context.parse(singular.at("entries").at(0).get<std::string>()),
                                   context.parse("x*x"))) == "proved",
          "Dual multiplication has determinant x^2 and the singular locus x=0.");
    const auto kernel = query(context, dual, 2, "left_kernel", Json::array({0,1}));
    check(kernel.at("entries") == Json::array({"0","1"}),
          "The singular dual multiplication map has the expected kernel certificate.");

    const auto candidate = Json::array({1,0,0,0, 0,"(-1)",0,0, 0,0,"(-1)",0, 0,0,0,1});
    const auto verified = query(context, quaternions, 4, "verify_automorphism", candidate);
    check(verified.at("verification") == "exact_residual_verified" && verified.at("determinant") == "1",
          "The nontrivial inner quaternion automorphism is verified exactly.");
    const auto zeroMap = query(context, quaternions, 4, "verify_automorphism", std::vector<int>(16,0));
    check(zeroMap.at("verification") == "failed_verification" &&
          zeroMap.at("multiplicative") == true && zeroMap.at("invertible") == false,
          "A singular multiplicative map fails automorphism verification.");
    auto conjugation = candidate;
    conjugation[15] = -1;
    const auto anti = query(context, quaternions, 4, "verify_automorphism", conjugation);
    check(anti.at("verification") == "failed_verification" &&
          anti.at("multiplicative") == false && anti.at("invertible") == true,
          "Quaternion conjugation reverses the product and fails automorphism verification.");

    auto family = candidate;
    family[5] = "u"; family[10] = "u";
    const auto residual = query(context, quaternions, 4, "automorphism_equations", family);
    check(residual.at("rows") == 16 && residual.at("columns") == 4 &&
          residual.at("coverage") == "unresolved_cases_remain",
          "Generic automorphism equations make no classification claim.");
    check(context.conditions().size() == 1 && context.conditions().front().relation == "nonzero" &&
          context.zero(context.sub(context.conditions().front().expression,context.parse("u"))) == "proved",
          "Generic automorphism equations retain the nonzero determinant condition.");
}

void exactNonorthogonalBasisChange() {
    ScalarContext context;
    Json request{
        {"algebra_id", "cross-product"}, {"dimension", 3}, {"terms", lieTable()},
        {"operation_name", "basis_change"},
        {"point", Json::array({1,"1/2",0, 0,1,0, 0,0,2})}
    };
    const auto changed = executeAlgebraStructure(context, request);
    check(changed.at("verification") == "exact_residual_verified" &&
          changed.at("certificate_kind") == "change_of_basis" &&
          changed.at("products_verified") == 9 && changed.at("rows") == 9 && changed.at("columns") == 3,
          "The exact change of basis certifies every ordered product.");
    const auto expect = [&](const Json& items, std::size_t index, std::string_view expected) {
        check(context.equal(context.parse(items.at(index).get<std::string>()), context.rational(expected)),
              "An exact basis-change coordinate differs from the independently computed rational.");
    };
    const auto& products = changed.at("entries");
    // a=e1, b=e2+e1/2 and c=2e3: a*b=c/2 and b*a=-c/2.
    expect(products, 5, "1/2");
    expect(products, 11, "-1/2");
    // a*c=-2e2=a-2b, and a*a=0, so (a*a)*b differs from a*(a*b).
    expect(products, 6, "1");
    expect(products, 7, "-2");
    expect(products, 0, "0");
    expect(products, 1, "0");
    expect(products, 2, "0");
    expect(changed.at("inverse_basis"), 1, "-1/2");
    expect(changed.at("inverse_basis"), 8, "1/2");

    request["algebra_id"] = "quaternion";
    request["dimension"] = 4;
    request["terms"] = quaternionTable();
    request["point"] = Json::array({2,1,0,0, 0,1,"1/3",0, 0,0,1,0, 0,0,0,2});
    request["basis_metadata"] = {
        {"unit", {1,0,0,0}},
        {"metric", {{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}},
        {"conjugation", {{1,0,0,0},{0,-1,0,0},{0,0,-1,0},{0,0,0,-1}}}
    };
    const auto quaternion = executeAlgebraStructure(context, request);
    check(quaternion.at("products_verified") == 16 && quaternion.at("invertible") == true,
          "An invertible rational quaternion basis is certified.");
    expect(quaternion.at("unit"), 0, "1/2");
    expect(quaternion.at("metric").at(1), 1, "2");
    expect(quaternion.at("metric").at(1), 2, "1/3");
    expect(quaternion.at("metric").at(2), 2, "10/9");
    expect(quaternion.at("conjugation").at(0), 1, "1");
    expect(quaternion.at("conjugation").at(1), 1, "-1");

    request["point"].at(15) = 0;
    const auto singular = executeAlgebraStructure(context, request);
    check(singular.at("verification") == "failed_verification" && singular.at("invertible") == false &&
          singular.at("products_verified") == 0 && !singular.contains("entries"),
          "A singular map yields an exact rejection and no transformed table.");
    request["point"].at(15) = 2;
    request["point"].at(6) = "sqrt(2)";
    bool rejected = false;
    try { executeAlgebraStructure(context, request); }
    catch (const Error& failure) { rejected = failure.status == 1; }
    check(rejected, "An undeclared radical field cannot be passed off as a rational basis change.");
    request["point"].at(6) = 0.5;
    rejected = false;
    try { executeAlgebraStructure(context, request); }
    catch (const Error& failure) { rejected = failure.status == 1; }
    check(rejected, "An approximate coordinate is excluded from exact basis-change verification.");
}


void exactGeneratedClosures() {
    ScalarContext context;
    // The generator e1 produces e2, e3 and e4 successively by right multiplication.
    Json chain = Json::array();
    term(chain, 0, 0, 1, "1/3");
    term(chain, 1, 0, 2, "1");
    term(chain, 2, 0, 3, "1");
    Json request{{"algebra_id", "nilpotent-chain"}, {"dimension", 4}, {"terms", chain},
        {"operation_name", "generated_subalgebra"}, {"point_columns", 1},
        {"point", {1,0,0,0}}};
    const auto generated = executeAlgebraStructure(context, request);
    check(generated.at("dimension") == 4 && generated.at("checked_products") == 16 &&
          generated.at("verification") == "algebraic_certificate_verified",
          "A single seed generates four dimensions through successive nonassociative products.");
    const auto& steps = generated.at("generation");
    check(steps.at(0).at("kind") == "seed" && steps.at(1).at("kind") == "internal_product" &&
          steps.at(2).at("left") == 1 && steps.at(2).at("right") == 0 &&
          steps.at(3).at("left") == 2 && steps.at(3).at("right") == 0,
          "The exact witness preserves the order of its successive products.");
    for (const auto diagonal : {5, 10, 15})
        check(context.equal(context.parse(generated.at("entries").at(diagonal).get<std::string>()),
                            context.rational("1/3")),
              "The generated basis retains exact thirds.");

    Json table = Json::array();
    term(table, 0, 1, 0, "1");
    request = {{"algebra_id", "asymmetric"}, {"dimension", 2}, {"terms", table},
        {"operation_name", "generated_left_ideal"}, {"point_columns", 2},
        {"point", {0,0,1,"1/7"}}};
    const auto left = executeAlgebraStructure(context, request);
    check(left.at("dimension") == 2 && left.at("checked_products") == 4 &&
          left.at("generation").at(1).at("kind") == "ambient_left_multiplication",
          "A*I adds the ambient-left product and disregards a dependent second seed.");
    request["operation_name"] = "generated_right_ideal";
    const auto right = executeAlgebraStructure(context, request);
    check(right.at("entries") == Json::array({"0","1"}) && right.at("checked_products") == 2,
          "I*A keeps just the seed subspace.");
    request["operation_name"] = "generated_two_sided_ideal";
    const auto twoSided = executeAlgebraStructure(context, request);
    check(twoSided.at("dimension") == 2 && twoSided.at("checked_products") == 8,
          "A two-sided ideal is checked against both ordered ambient actions.");
    request["point"] = {0,0,0,0};
    const auto zero = executeAlgebraStructure(context, request);
    check(zero.at("rows") == 2 && zero.at("columns") == 0 && zero.at("entries").empty(),
          "Zero seeds generate the zero space, without adding an ambient identity.");

    std::size_t work = 0;
    ScalarContext limited(false, [&](std::size_t amount) {
        work += amount;
        if (work > 60) throw Error(7, "Test allowance");
    });
    request["point"] = {0,0,1,"1/7"};
    bool stopped = false;
    try { executeAlgebraStructure(limited, request); }
    catch (const Error& failure) { stopped = failure.status == 7; }
    check(stopped, "Exact generated closures observe operation accounting.");
}

void coordinateEulerLagrange() {
    ScalarContext context;
    auto oscillator = Json{{"entries", {"(m*v*v-k*q*q)/2"}},
        {"coordinates", {"q"}}, {"velocities", {"v"}}, {"accelerations", {"a"}}};
    const auto equation = executeEulerLagrange(context, oscillator).at("entries").at(0).get<std::string>();
    check(context.zero(context.sub(context.parse(equation), context.parse("m*a+k*q"))) == "proved",
          "The scalar Lagrangian yields the oscillator equation m*a+k*q=0.");
    const auto conservation = executeDirectional(context, {{"entries", {"(m*v*v+k*q*q)/2"}},
        {"variables", {"q","v"}}, {"direction", {"v","-k*q/m"}}});
    check(context.zero(context.parse(conservation.at("entries").at(0).get<std::string>())) == "proved" &&
          !context.conditions().empty() && context.conditions().front().relation == "nonzero",
          "The oscillator energy is conserved on solutions with nonzero mass.");
    context.clearConditions();

    // A scalar pairing with the quaternion unit turns ordered algebra products
    // into an ordinary first-order scalar action in their chosen coordinates.
    const auto scalarL = context.parse("((-x*x-y*y)-(-vx*vx-vy*vy))/2");
    const auto equations = executeEulerLagrange(context, {{"entries",{context.source(scalarL)}},
        {"coordinates", {"x","y"}}, {"velocities", {"vx","vy"}}, {"accelerations", {"ax","ay"}}}).at("entries");
    check(context.zero(context.sub(context.parse(equations.at(0).get<std::string>()),context.parse("ax+x"))) == "proved" &&
          context.zero(context.sub(context.parse(equations.at(1).get<std::string>()),context.parse("ay+y"))) == "proved",
          "A scalar selected from an algebra-product action yields both coordinate equations.");

    oscillator["entries"] = {"t*v"};
    oscillator["time"] = "t";
    check(executeEulerLagrange(context, oscillator).at("entries") == Json::array({"1"}),
          "Euler-Lagrange equations include the explicit time derivative of momentum.");
    oscillator["entries"] = {"a*v"};
    bool refused = false;
    try { executeEulerLagrange(context, oscillator); } catch (const Error& error) { refused = error.status == 1; }
    check(refused, "The first-order variational operator refuses an acceleration inside L.");
}
void enumeratesFullyBracketedWords() {
    ScalarContext context;
    const std::size_t counts[]{1, 2, 12, 120, 1680};
    for (std::size_t degree = 1; degree <= 5; ++degree) {
        const auto result = executeMultilinearWords(context, {{"degree", degree}, {"entries", Json::array()}});
        check(result.at("word_count") == counts[degree - 1], "Every permutation and bracketing is enumerated.");
        check(result.at("words").size() == counts[degree - 1] &&
              result.at("quotient_dimension") == counts[degree - 1], "Enumeration without relations retains every word.");
    }
    auto result = executeMultilinearWords(context, {{"degree", 3}, {"entries", Json::array()}});
    check(result.at("words")[0] == "((x1*x2)*x3)" && result.at("words")[1] == "(x1*(x2*x3))" &&
          result.at("words")[2] == "((x1*x3)*x2)", "The word order is stable and retains grouping.");

    result = executeMultilinearWords(context, {{"degree", 5}, {"permutations", "fixed"}, {"entries", Json::array()}});
    check(result.at("word_count") == 14, "Fixed leaf order enumerates all Catalan bracketings.");
}

void checksExplicitWordQuotients() {
    ScalarContext context;
    const auto result = executeMultilinearWords(context, {
        {"degree", 4}, {"permutations", "fixed"},
        {"identity_rows", 3}, {"identity_columns", 5},
        {"entries", {"1","1/2","0","-1","0", "0","1","-1","0","0", "2","1","0","-2","0"}}
    });
    check(result.at("verification") == "exact_quotient_projection_verified" &&
          result.at("identity_rank") == 2 && result.at("quotient_dimension") == 3 &&
          result.at("entries") == Json::array({"3","4","5"}), "A dependent relation must not lower the quotient dimension.");
    const auto& projection = result.at("projection");
    check(projection.at("rows") == 3 && projection.at("columns") == 5, "Return one projection row per basis representative.");
    const std::string_view expected[]{"-1/2","1","1","0","0", "1","0","0","1","0", "0","0","0","0","1"};
    for (std::size_t i = 0; i < std::size(expected); ++i) {
        const auto value = context.parse(projection.at("entries")[i].get<std::string>());
        check(context.isZero(context.sub(value, context.parse(expected[i]))), "An exact quotient coordinate is incorrect.");
    }
    const auto trivial = executeMultilinearWords(context, {
        {"degree", 2}, {"identity_rows", 2}, {"identity_columns", 2}, {"entries", {1,0,0,1}}
    });
    check(trivial.at("quotient_dimension") == 0 && trivial.at("projection").at("entries").empty() &&
          trivial.at("projection").at("columns") == 2, "The zero quotient has a verified zero-row projection.");
}

void rejectsInvalidWordQuotients() {
    const auto checkRejected = [](const Json& input, int status) {
        ScalarContext context;
        bool rejected = false;
        try { (void)executeMultilinearWords(context, input); }
        catch (const Error& error) { rejected = error.status == status; }
        check(rejected, "Unsupported word enumeration or relation data should be rejected.");
    };
    checkRejected({{"degree", 6}, {"entries", Json::array()}}, 1);
    checkRejected({{"degree", 2}, {"permutations", "symmetric"}, {"entries", Json::array()}}, 1);
    checkRejected({{"degree", 2}, {"identity_rows", 1}, {"identity_columns", 1}, {"entries", {1}}}, 1);
    checkRejected({{"degree", 2}, {"identity_rows", 1}, {"identity_columns", 2}, {"entries", {1,0.5}}}, 1);
    checkRejected({{"degree", 4}, {"identity_rows", 1}, {"identity_columns", 120}, {"entries", Json::array()}}, 7);

    std::size_t work = 0;
    ScalarContext limited(false, [&](std::size_t amount) {
        work += amount;
        if (work > 100) throw Error(7, "Test allowance");
    });
    bool limitedEnumeration = false;
    try { (void)executeMultilinearWords(limited, {{"degree", 5}, {"entries", Json::array()}}); }
    catch (const Error& error) { limitedEnumeration = error.status == 7; }
    check(limitedEnumeration, "Word enumeration observes host accounting.");
}

void checksAssociativeDeformationObstructions() {
    ScalarContext context;
    auto terms = Json::array();
    term(terms,0,0,0,"1");
    term(terms,0,1,1,"1");
    term(terms,1,0,1,"1");
    const auto report = query(context, terms, 2, "associative_deformation", {0,0,0,0,1,0,0,2});
    check(report.at("outcome") == "second_order_lifted" && report.at("has_correction") == 1 &&
          report.at("rows") == 2 && report.at("columns") == 4, "The dual basis direction has a verified correction.");
    check(report.at("second_order_defect").at("entries")[9] == "2",
          "The uncorrected dual direction must have a nonzero quadratic associator.");
    check(std::any_of(report.at("entries").begin(), report.at("entries").end(),
          [](const auto& value) { return value != "0"; }), "The returned correction is nontrivial.");

    const auto invalid = query(context, terms, 2, "associative_deformation", {0,1,0,0,0,0,0,0});
    check(invalid.at("outcome") == "invalid_first_order_direction" &&
          !invalid.contains("entries") && context.isZero(context.add(context.parse(invalid.at("first_order_defect").at("entries")[1].get<std::string>()), context.integer(1))),
          "A direction failing at first order is rejected with an exact residual.");

    const auto obstructed = query(context, Json::array(), 2, "associative_deformation", {0,0,0,0,1,0,0,1});
    check(obstructed.at("outcome") == "second_order_obstructed" && obstructed.at("linear_rank") == 0 &&
          obstructed.at("obstruction_verified") == 1 && !obstructed.contains("entries"),
          "A nonassociative first-order direction on the zero algebra is genuinely obstructed.");
    check(obstructed.at("left_witness").at("columns") == 16 &&
          !context.isZero(context.parse(obstructed.at("witness_pairing").get<std::string>())),
          "The exact left witness separates the right-hand side from the image.");

    const Json exponents={"0","0","0","0","0","0","0","1/2","0","0","0","0","0","0"};
    const auto dualUnits=query(context,terms,2,"basis_dimensions",exponents);
    check(dualUnits["dimensionless_compatible"]==1&&dualUnits["structure_terms_checked"]==3,
          "A dimensionful dual basis direction with a zero square was rejected.");
    term(terms,1,1,0,"-1");
    const auto complexUnits=query(context,terms,2,"basis_dimensions",exponents);
    check(complexUnits["non_dimensionless_terms"]==1&&complexUnits["entries"].at(33)=="1",
          "A dimensionful square did not recover its required exact SI exponent.");

    const auto nonassoc = query(context, lieTable(), 3, "associative_deformation", std::vector<int>(27));
    check(nonassoc.at("outcome") == "non_associative_base" && nonassoc.contains("base_defect"),
          "A nonassociative table cannot serve as the associative base.");
}

void enumeratesFixedDimensionCoordinateSpaces() {
    ScalarContext context;
    const auto spaces = [&](const Json& terms, int n, int k, std::string_view kind) {
        return executeAlgebraStructure(context, {{"algebra_id", "test-table"}, {"dimension", n}, {"terms", terms},
            {"operation_name", "coordinate_spaces"}, {"subspace_dimension", k}, {"space_kind", kind}});
    };
    const auto h = quaternionTable();
    const auto sub = spaces(h, 4, 2, "subalgebra");
    check(sub.at("candidate_count") == 6 && sub.at("space_count") == 3 && sub.at("excluded_count") == 3,
          "The quaternion coordinate planes consist of three closed and three excluded planes.");
    check(sub.at("entries") == Json::array({"1","1","1","1","0","0","0","1","0","0","0","1"}),
          "The quaternion coordinate planes must pair the unit with exactly one imaginary direction.");
    for (const auto& rejection : sub.at("rejections")) {
        const auto& subset = rejection.at("basis_subset");
        check(std::find(subset.begin(), subset.end(), rejection.at("outside")) == subset.end() &&
              !context.isZero(context.parse(rejection.at("coefficient").get<std::string>())),
              "A rejection has a nonzero output outside the candidate.");
    }
    const auto ideals = spaces(h, 4, 2, "two_sided_ideal");
    check(ideals.at("columns") == 0 && ideals.at("excluded_count") == 6 && ideals.at("entries").empty(),
          "Quaternion coordinate planes are not two-sided ideals.");
    check(spaces(h, 4, 0, "left_ideal").at("space_count") == 1 &&
          spaces(h, 4, 4, "two_sided_ideal").at("space_count") == 1, "The zero and whole spaces are included.");

    auto upper = Json::array();
    term(upper,0,0,0,"1");
    term(upper,0,1,1,"1");
    term(upper,1,2,1,"1");
    term(upper,2,2,2,"1");
    const auto left = spaces(upper, 3, 1, "left_ideal");
    const auto right = spaces(upper, 3, 1, "right_ideal");
    check(left.at("entries") == Json::array({"1","0","0","1","0","0"}) &&
          right.at("entries") == Json::array({"0","0","1","0","0","1"}),
          "Ordered multiplication distinguishes coordinate left ideals from right ideals.");
}

void checksSubspaceChartClosureEquations() {
    ScalarContext context;
    auto terms = Json::array();
    term(terms,0,0,0,"1");
    term(terms,0,1,1,"1");
    term(terms,1,0,1,"1");
    term(terms,0,2,2,"1");
    term(terms,2,0,2,"1");
    const auto queryChart = [&](const Json& coords, const Json& pivots, std::size_t k, std::string_view kind) {
        return executeAlgebraStructure(context, {{"algebra_id","square_zero_plane"},{"dimension",3},{"terms",terms},
            {"operation_name","subspace_closure"},{"point",coords},{"pivot_rows",pivots},
            {"chart_columns",k},{"space_kind",kind}});
    };
    const auto continuous = queryChart({0,1,"x"},{2},1,"two_sided_ideal");
    check(continuous.at("closure_status") == "all_chart_parameters" &&
          continuous.at("columns") == 6 && continuous.at("rows") == 2,
          "The square-zero radical chart is a continuous family of ideals.");

    const auto graph = queryChart({1,"x","y"},{1},1,"subalgebra");
    check(graph.at("closure_status") == "conditions_required" && graph.at("entries") == Json::array({"x","y"}),
          "The graph chart closes exactly where both radical components vanish.");
    const auto obstruction = queryChart({1,1,0},{1},1,"subalgebra");
    check(obstruction.at("closure_status") == "no_chart_parameters", "A constant nonzero residual is decisive.");
    bool refused = false;
    try { (void)queryChart({2,0,0},{1},1,"subalgebra"); }
    catch (const Error& error) { refused = error.status == 1; }
    check(refused, "The requested pivot block must be the identity.");

    const auto plane = queryChart({0,"v",1,0,0,1},{2,3},2,"two_sided_ideal");
    check(plane.at("closure_status") == "conditions_required" && plane.at("columns") == 12,
          "A two-dimensional graph uses each ordered product and retains its nonzero equations.");
}

void checksOrderedMultiplicationSolves() {
    Json table=Json::array();
    for(int coordinate=0;coordinate<3;++coordinate) {
        term(table,0,coordinate,coordinate,"1");
        if(coordinate!=0)term(table,coordinate,0,coordinate,"1");
    }
    term(table,1,2,2,"1");
    const auto call=[&](const char* side,Json multiplier,Json rhs){
        ScalarContext context;
        return executeAlgebraStructure(context,{{"algebra_id","ordered-test"},{"dimension",3},{"terms",table},
            {"operation_name",side},{"point",std::move(multiplier)},{"rhs",std::move(rhs)}});
    };
    const auto left=call("solve_left",{0,1,0},{0,0,"1/3"});
    check(left.at("solve_kind")=="affine_family"&&left.at("side")=="left"&&left.at("has_solution")==1&&
          left.at("rank")==2&&left.at("nullity")==1&&left.at("entries")==Json({"0","0","1/3"})&&
          left.at("nullspace").at("entries")==Json({"0","1","0"})&&
          left.at("verification")=="exact_ordered_product_checked",
          "The left affine solution or its exact direction was lost.");
    const auto right=call("solve_right",{0,1,0},{0,0,"1/3"});
    check(right.at("solve_kind")=="inconsistent"&&right.at("side")=="right"&&right.at("has_solution")==0&&
          right.at("entries").empty()&&right.at("rank")==1&&right.at("nullity")==2&&
          right.at("left_witness").at("entries")==Json({"0","0","1"})&&right.at("witness_pairing")=="1/3",
          "The right ordered product did not find its incompatibility witness.");
    const auto unique=call("solve_left",{1,1,0},{0,0,"1/3"});
    check(unique.at("solve_kind")=="unique"&&unique.at("rank")==3&&unique.at("nullity")==0&&
          unique.at("entries")==Json({"0","0","1/6"}),
          "The unique rational ordered solution was incorrectly sampled or rounded.");
    const auto free=call("solve_right",{0,0,0},{0,0,0});
    check(free.at("solve_kind")=="affine_family"&&free.at("rank")==0&&free.at("nullity")==3,
          "A homogeneous zero product lost its whole solution space.");
    bool rejected=false;
    try { call("solve_left",{0,1,0},{0,0,"sqrt(2)"}); }
    catch(const Error& error){rejected=error.status==1;}
    check(rejected,"An unsupported irrational target was accepted as an exact rational solve.");
}

Json monogenicTable(const char* id,const std::vector<int>& relation, bool specifyUnit = true) {
    const auto n=relation.size();
    std::vector<std::vector<int>> powers(2*n-1,std::vector<int>(n));
    for(std::size_t order=0;order<powers.size();++order) {
        if(order<n) powers[order][order]=1;
        else for(std::size_t exponent=0;exponent<n;++exponent)
            for(std::size_t i=0;i<n;++i)
                powers[order][i]-=relation[exponent]*powers[order-n+exponent][i];
    }
    auto terms=Json::array();
    for(std::size_t left=0;left<n;++left)
        for(std::size_t right=0;right<n;++right)
            for(std::size_t i=0;i<n;++i)
                if(powers[left+right][i])terms.push_back({left,right,i,powers[left+right][i]});
    Json result={{"algebra_id",id},{"coefficient_domain","rational"},{"dimension",n},
                 {"unit",nullptr},{"terms",std::move(terms)}};
    if(specifyUnit)result["unit"]=powers.front();
    return result;
}

void splitRationalIsomorphismAndAutomorphisms() {
    const auto solve=[](const Json& request) {
        ScalarContext context;
        return executeAlgebraStructure(context,request);
    };
    const auto source=monogenicTable("split-four",{0,0,1,-2});
    const auto shifted=monogenicTable("shifted-four",{36,-60,37,-10},false);
    Json query={{"operation_name","search_isomorphism"},{"search_scope","rational_split_monogenic"},
                {"source",source},{"target",shifted}};
    const auto found=solve(query);
    if(found.at("outcome")=="unresolved"&&found.value("diagnostic",std::string{}).find("FLINT")!=std::string::npos)return;
    check(found.at("outcome")=="certified_isomorphism"&&found.at("products_verified")==16&&
          found.at("source_local_lengths")==Json::array({2,2})&&
          found.at("target_generator_image")==Json::array({"(-2)","1","0","0"}),
          "The complete split scope must verify a translated nonsigned map and recover the target unit.");
    auto automorphism=query;
    automorphism["target"]=source;
    automorphism["factor_order"]={2,1};
    automorphism["local_jets"]={-2,3};
    const auto exchanged=solve(automorphism);
    check(exchanged.at("outcome")=="certified_isomorphism"&&exchanged.at("products_verified")==16&&
          exchanged.at("target_generator_image")[0]=="1",
          "Equal-length local factors and arbitrary nonzero local linear coefficients give a verified automorphism.");
    automorphism["local_jets"]={0,3};
    bool rejected=false;
    try { (void)solve(automorphism); }
    catch(const Error& error) { rejected=error.status==1; }
    check(rejected,"A singular local jet cannot define an automorphism.");
    query["target"]=monogenicTable("other-local-lengths",{0,0,0,-1});
    const auto obstructed=solve(query);
    check(obstructed.at("outcome")=="no_rational_isomorphism"&&
          obstructed.at("verification")=="exact_local_length_obstruction"&&
          obstructed.at("target_local_lengths")==Json::array({1,3}),
          "The exact local dimensions should obstruct any rational change of basis.");
    query["target"]=monogenicTable("nonsplit",{-2,0,0,0});
    const auto unresolved=solve(query);
    check(unresolved.at("execution")=="partial"&&unresolved.at("outcome")=="unresolved",
          "A nonsplit input must stay outside the certified split class.");
}

void rationalQuadraticResidueFieldMaps() {
    const auto run=[](const Json& query) {
        ScalarContext context;
        return executeAlgebraStructure(context,query);
    };
    const auto source=monogenicTable("Q-times-Q-sqrt2",{0,-2,0});
    const auto shifted=monogenicTable("Q-times-Q-shifted-sqrt8",{7,-5,-3},false);
    Json request={{"operation_name","search_isomorphism"},{"search_scope","rational_quadratic_etale"},
                  {"source",source},{"target",shifted}};
    const auto scaled=run(request);
    if(scaled.at("outcome")=="unresolved"&&scaled.value("diagnostic",std::string{}).find("FLINT")!=std::string::npos)return;
    check(scaled.at("outcome")=="certified_isomorphism"&&scaled.at("products_verified")==9,
          "The shifted and scaled quadratic fields must be isomorphic.");
    ScalarContext exact;
    const auto& generator=scaled.at("target_generator_image");
    check(exact.equal(exact.parse(generator[0].get<std::string>()),exact.rational("-1/2"))&&
          exact.equal(exact.parse(generator[1].get<std::string>()),exact.rational("1/2"))&&
          exact.isZero(exact.parse(generator[2].get<std::string>())),
          "A semisimple nonsplit cubic table must admit the verified rational shift and scale.");
    request["target"]=monogenicTable("Q-times-Q-sqrt3",{0,-3,0});
    const auto negative=run(request);
    check(negative.at("outcome")=="no_rational_isomorphism"&&
          negative.at("verification")=="exact_residue_field_obstruction",
          "Different quadratic square classes must exclude every rational isomorphism.");
    const auto repeated=monogenicTable("Q-times-two-isomorphic-quadratic-fields",{0,-2,12,-1,-6});
    request["source"]=repeated;
    request["target"]=repeated;
    request["factor_order"]={1,3,2};
    request["conjugate_factors"]={0,0,1};
    const auto automorphism=run(request);
    check(automorphism.at("outcome")=="certified_isomorphism"&&automorphism.at("products_verified")==25&&
          automorphism.at("matched_factors")[1].at("source_factor")==3&&
          automorphism.at("matched_factors")[2].at("conjugated")==true,
          "Repeated isomorphic quadratic fields should permute and conjugate independently.");
    request["conjugate_factors"]={1,0,0};
    bool rejected=false;
    try { (void)run(request); } catch(const Error& error) { rejected=error.status==1; }
    check(rejected,"A rational residue factor must reject a conjugation flag.");
    request.erase("conjugate_factors");
    request.erase("factor_order");
    request["source"]=source;
    request["target"]=monogenicTable("nonsplit-cubic",{-2,0,0});
    const auto unresolved=run(request);
    check(unresolved.at("execution")=="partial"&&unresolved.at("outcome")=="unresolved",
          "An irreducible cubic factor must stay outside the declared exact scope.");
}

void polynomialMultiplicationFamilyLoci() {
    auto input=monogenicTable("cubic",{0,0,0});
    input["operation_name"]="polynomial_multiplication_family";
    input["parameter"]="t";
    std::vector<int> first(27), second(27);
    first[4]=-1;
    second[4]=1;
    input["first_direction"]=first;
    input["second_direction"]=second;
    ScalarContext context;
    const auto result=executeAlgebraStructure(context,input);
    check(result.at("associativity_status")=="isolated_real"&&result.at("associative_root_count")==2&&
          result.at("commutativity_status")=="all_real"&&result.at("unit_status")=="all_real"&&
          result.at("first_nonzero_associator_order")==1,
          "Every associativity condition of the quadratic family should reduce to t(t-1)=0.");
    const auto equation=context.parse(result.at("entries")[0].get<std::string>());
    check(context.isZero(context.expand(context.sub(equation,context.parse("t^2-t")))),
          "The normalized common equation must represent the full real parameter locus.");
    auto irrational=input;
    irrational["terms"].push_back({1,1,0,-2});
    first[4]=0;
    irrational["first_direction"]=first;
    const auto algebraic=executeAlgebraStructure(context,irrational);
    check(algebraic.at("associative_root_count")==2&&algebraic.at("first_nonzero_associator_order")==0&&
          algebraic.at("associative_locus").at("isolating_intervals").size()==2,
          "The exact family should isolate two irrational admissible parameters and detect the base defect.");
    auto identity=input;
    identity.erase("second_direction");
    identity["first_direction"]=std::vector<int>(27);
    const auto all=executeAlgebraStructure(context,identity);
    check(all.at("associativity_status")=="all_real"&&all.at("joint_status")=="all_real"&&
          all.at("first_nonzero_associator_order")==-1,
          "The constant associative family must cover all real parameters.");
}

void rejectsInvalidInputAndHonoursBudget() {
    ScalarContext context;
    bool rejected = false;
    try {
        query(context, Json::array({Json::array({0, 0, 0, 0.5})}), 1, "derivations");
    } catch (const Error& error) { rejected = error.status == 1; }
    check(rejected, "An approximate structure coefficient is rejected.");

    std::size_t work = 0;
    ScalarContext limited(false, [&](std::size_t amount) {
        work += amount;
        if (work > 100) throw Error(7, "Test allowance");
    });
    rejected = false;
    try { query(limited, quaternionTable(), 4, "derivations"); }
    catch (const Error& error) { rejected = error.status == 7; }
    check(rejected, "Structure elimination observes host cancellation/work accounting.");
}
}

int main() {
    try {
        structureAndCertification();
        exactDirectionalDerivatives();
        exactLociAndAutomorphisms();
        exactNonorthogonalBasisChange();
        exactGeneratedClosures();
        coordinateEulerLagrange();
        enumeratesFullyBracketedWords();
        checksExplicitWordQuotients();
        rejectsInvalidWordQuotients();
        checksAssociativeDeformationObstructions();
        enumeratesFixedDimensionCoordinateSpaces();
        checksSubspaceChartClosureEquations();
        checksOrderedMultiplicationSolves();
        splitRationalIsomorphismAndAutomorphisms();
        rationalQuadraticResidueFieldMaps();
        polynomialMultiplicationFamilyLoci();
        rejectsInvalidInputAndHonoursBudget();
        std::cout << "Exact algebra structure and directional derivative checks passed.\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return EXIT_FAILURE;
    }
}
