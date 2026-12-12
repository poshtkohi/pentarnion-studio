#include "symbolic_algebraic_field.hpp"
#include "symbolic_core.hpp"

#include <nlohmann/json.hpp>

#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using Json = nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeAlgebraicField;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

Json tableRequest() {
    // Ordered unital three-dimensional algebra: e^2=f, ef=a*e and fe=0.
    return {{"variables", {"a"}}, {"modulus", {"-1", "-1", "0", "1"}},
            {"matrix_rows", 9}, {"matrix_columns", 3},
            {"entries", {"1","0","0", "0","1","0", "0","0","1",
                         "0","1","0", "0","0","1", "0","a^3-1","0",
                         "0","0","1", "0","0","0", "0","0","0"}},
            {"unit", {"1","0","0"}}, {"left", {"0","1","0"}}, {"right", {"0","0","1"}}};
}

Json definitionRequest() {
    // Triangular matrices in basis E11, E12, E22.
    return {{"variables", {"a"}}, {"modulus", {"-1", "-1", "0", "1"}},
            {"dimension", 3}, {"algebra_id", "ordered-triangular"}, {"coefficient_domain", "rational"},
            {"terms", {{0,0,0,"1"}, {0,1,1,"1"}, {1,2,1,"1"}, {2,2,2,"1"}}},
            {"point", {"1","a","0", "0","1","0", "0","0","1"}},
            {"unit", {"1","0","1"}}, {"metric", {"1","0","0", "0","1","0", "0","0","1"}},
            {"lower", "1"}, {"upper", "3/2"}};
}

Json run(const Json& request, std::string_view action = "algebraic_table") {
    ScalarContext context;
    return executeAlgebraicField(context, request, action).value();
}

bool rejected(const Json& request, int status, std::string_view action = "algebraic_table") {
    try { (void)run(request, action); }
    catch (const Error& error) { return error.status == status; }
    return false;
}

void explicitTable() {
    auto request = tableRequest();
    const auto result = run(request);
    const Json zero={"0","0","0"}, a={"0","1","0"};
    require(result.at("products_verified")==9 && result.at("verification")=="exact_residual_verified",
            "The ordered algebraic table certificate is incomplete.");
    require(result.at("power_basis_coefficients").at(16)==a && result.at("power_basis_coefficients").at(22)==zero,
            "The exact ordered structure constants were not reduced in the coefficient field.");
    require(result.at("matrices").at("product").at("power_basis_coefficients")==Json({zero,a,zero}),
            "ef must equal a*e.");
    std::swap(request["left"], request["right"]);
    require(run(request).at("matrices").at("product").at("power_basis_coefficients")==Json({zero,zero,zero}),
            "The reversed product fe must vanish.");

    auto inverse = tableRequest();
    inverse["entries"][16] = "1/a";
    const Json reciprocal={"-1","0","1"};
    require(run(inverse).at("power_basis_coefficients").at(16)==reciprocal,
            "1/a must reduce to a^2-1 in the cubic field.");
}

void definitionBasis() {
    auto request = definitionRequest();
    const auto report = run(request, "algebraic_basis_change");
    const auto& matrices = report.at("matrices");
    const Json a={"0","1","0"}, minusA={"0","-1","0"}, metric={"1","0","1"};
    require(report.at("rank")==3 && report.at("algebra_id")=="ordered-triangular" &&
            report.at("generator_embedding")=="isolated_real" && report.at("field_degree")==3,
            "The full-rank source certificate lost field or algebra metadata.");
    require(report.at("power_basis_coefficients").at(9)==a &&
            report.at("power_basis_coefficients").at(15)==minusA,
            "The exact transported structure did not preserve operand order.");
    require(matrices.at("inverse_basis").at("power_basis_coefficients").at(1)==minusA,
            "The exact inverse is incorrect.");
    require(matrices.at("metric").at("power_basis_coefficients").at(4)==metric,
            "The transformed bilinear metric is incorrect.");

    request["point"][4]="a^3-a-1";
    const auto rank = run(request, "algebraic_basis_change");
    require(rank.at("rank")==2 && rank.at("invertible")==false && !rank.contains("entries") &&
            rank.at("verification")=="exact_rank_verified",
            "A singular basis must report its rank without a transformed table.");
}

void invalidInputs() {
    auto bad = tableRequest();
    bad["modulus"]={"0","0","0","1"};
    require(rejected(bad,1), "A reducible modulus was accepted.");
    bad = tableRequest();
    bad["entries"][16]="(a^3-a-1)/(a^3-a-1)";
    require(rejected(bad,2), "A denominator zero in the field was accepted.");
    bad = tableRequest();
    bad["entries"][16]="b";
    require(rejected(bad,1), "An undeclared coefficient was accepted.");
    bad = tableRequest();
    bad["unit"]={"0","1","0"};
    require(rejected(bad,1), "An invalid claimed unit was accepted.");
    bad = tableRequest();
    bad["conjugation"]={"1","0","0","0","1","0","0","0","1"};
    require(rejected(bad,1), "A map that fails to reverse products was accepted.");
    bad = tableRequest();
    bad.erase("right");
    require(rejected(bad,1), "An incomplete product operand pair was accepted.");
    bad = definitionRequest();
    bad["coefficient_domain"]="floating";
    require(rejected(bad,1,"algebraic_basis_change"), "A floating source algebra was certified as exact.");
}
}

int main() {
    try {
        explicitTable();
        definitionBasis();
        invalidInputs();
        std::cout << "Exact algebraic multiplication tables and basis certificates verified.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
