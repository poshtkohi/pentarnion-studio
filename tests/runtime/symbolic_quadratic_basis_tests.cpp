#include "symbolic_structure.hpp"

#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using Json=nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeAlgebraStructure;

void check(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}

Json request() {
    // Upper triangular 2x2 matrices in the ordered basis E11, E12, E22.
    return {{"operation_name","quadratic_basis_change"},{"dimension",3},
            {"algebra_id","ordered-triangular"},{"coefficient_domain","rational"},
            {"terms",{{0,0,0,"1"},{0,1,1,"1"},{1,2,1,"1"},{2,2,2,"1"}}},
            {"generator","a"},{"radicand","2"},{"embedding","positive_real"},
            {"point",{"1","a","0","0","1","0","0","0","1"}},
            {"basis_metadata",{{"unit",{"1","0","1"}},{"metric",{{"1","0","0"},{"0","1","0"},{"0","0","1"}}}}}};
}

void products() {
    ScalarContext context;
    const auto report=executeAlgebraStructure(context,request());
    check(report.at("invertible")==true&&report.at("products_verified")==9&&
          report.at("verification")=="exact_residual_verified"&&report.at("evidence")=="exact_identity_checked",
          "the exact basis certificate did not verify ordered products");
    const auto& coefficients=report.at("coefficient_pairs");
    const Json zero={"0","0"},one={"1","0"},generator={"0","1"},negative={"0","-1"};
    check(coefficients.at(4)==one&&coefficients.at(9)==generator&&coefficients.at(10)==zero&&
          coefficients.at(13)==generator&&coefficients.at(15)==negative&&coefficients.at(16)==one,
          "the transported left, right and square products failed exact independent identities");
    const auto& matrices=report.at("matrices");
    check(matrices.at("unit").at("coefficient_pairs")==Json::array({one,zero,one})&&
          matrices.at("inverse_basis").at("coefficient_pairs").at(1)==negative&&
          matrices.at("metric").at("coefficient_pairs").at(1)==generator&&
          matrices.at("metric").at("coefficient_pairs").at(4)==Json({"3","0"}),
          "the unit, inverse basis or Gram matrix did not transform exactly");
    const auto radical=context.parse(report.at("entries").at(9).get<std::string>());
    check(context.symbols(radical).empty()&&context.equal(radical,context.parse("sqrt(2)")),
          "exposed coefficients must use a closed exact real radical");

    auto switched=request();
    switched["embedding"]="negative_real";
    const auto embedded=executeAlgebraStructure(context,switched);
    check(embedded.at("coefficient_pairs")==coefficients&&
          context.equal(context.parse(embedded.at("entries").at(9).get<std::string>()),context.parse("-sqrt(2)")),
          "negative embedding did not select the corresponding closed radical");

    auto closed=request();
    closed.erase("generator");
    closed["point"][1]="sqrt(2)";
    check(executeAlgebraStructure(context,closed).at("coefficient_pairs")==coefficients,
          "the declared field did not accept a closed radical basis");
}

void rejection() {
    auto singular=request();
    singular["point"][4]="0";
    ScalarContext context;
    const auto deficient=executeAlgebraStructure(context,singular);
    check(deficient.at("invertible")==false&&deficient.at("rank")==2&&
          deficient.at("verification")=="exact_rank_verified"&&!deficient.contains("entries"),
          "a singular basis should report verified rank without a product table");
    auto rejects=[](Json input,int status) {
        ScalarContext fresh;
        try { (void)executeAlgebraStructure(fresh,input); }
        catch(const Error& error) { return error.status==status; }
        return false;
    };
    auto outside=request();
    outside["point"][1]="sqrt(3)";
    check(rejects(outside,1),"an unrelated radical silently entered the quadratic extension");
    auto floating=request();
    floating["coefficient_domain"]="floating";
    check(rejects(floating,1),"a floating input table was presented as exact");
    auto guarded=request();
    guarded["point"][4]="(a^2-2)/(a^2-2)";
    check(rejects(guarded,2),"a cancelled zero denominator was not detected in the selected field");
}
}

int main() {
    try {
        products();
        rejection();
        std::cout<<"Verified exact quadratic basis, ordered products and transformed metadata.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
