#include "symbolic_core.hpp"
#include "symbolic_structure.hpp"

#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeAlgebraStructure;
using nlohmann::json;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

json request(const char* operation) {
    // Basis (1,a,b) with a*a=b, b*a=a and a*b=b*b=0.
    return {{"operation_name",operation},{"dimension",3},{"algebra_id","table-aab"},
            {"terms", {{0,0,0,1},{0,1,1,1},{0,2,2,1},{1,0,1,1},{2,0,2,1},
                       {1,1,2,1},{2,1,1,1}}}};
}

void testTensors() {
    ScalarContext context;
    const auto product = executeAlgebraStructure(context, request("product_tensor"));
    check(product.at("rows")==3 && product.at("columns")==9 &&
          product.at("tensor_rank")==3 && product.at("first_pair")=="neither", "Product metadata is incorrect.");
    const std::size_t aTimesA = 2*9 + 1*3 + 1;
    const std::size_t bTimesA = 1*9 + 2*3 + 1;
    const std::size_t aTimesB = 1*9 + 1*3 + 2;
    const auto& products = product.at("entries");
    check(products[aTimesA]=="1" && products[bTimesA]=="1" && products[aTimesB]=="0",
          "Product tensor has the wrong orientation.");

    const auto commutator = executeAlgebraStructure(context, request("commutator_tensor"));
    const auto& commutators = commutator.at("entries");
    check(commutator.at("first_pair")=="antisymmetric" &&
          commutators[bTimesA]=="1" && commutators[aTimesB]=="(-1)", "Commutator tensor has the wrong antisymmetry.");

    const auto associator = executeAlgebraStructure(context, request("associator_tensor"));
    check(associator.at("rows")==3 && associator.at("columns")==27 && associator.at("tensor_rank")==4 &&
          associator.at("contracted")==false && associator.at("evidence")=="exact_identity_checked",
          "Associator tensor metadata is incorrect.");
    const auto& associators = associator.at("entries");
    const std::size_t aAa = 1*27 + (1*3 + 1)*3 + 1;
    check(associators[aAa]=="1" && associator.at("first_pair")!="antisymmetric",
          "The nonalternative table must retain (a*a)*a-a*(a*a).");
}

void testContractions() {
    ScalarContext context;
    auto operation = request("associator_tensor");
    operation["tensor_arguments"]={{"0","u","0"},{"0","2","0"},{"0","1/3","0"}};
    const auto result = executeAlgebraStructure(context, operation);
    const auto& entries = result.at("entries");
    const auto evaluated = context.parse(entries[1].get<std::string>());
    const auto expected = context.mul(context.rational("2/3"),context.variable("u"));
    check(result.at("columns")==1 && result.at("contracted")==true &&
          entries[0]=="0" && context.equal(evaluated,expected) && entries[2]=="0",
          "An exact symbolic contraction lost its order or rational factor.");

    auto commutator = request("commutator_tensor");
    commutator["tensor_arguments"]={{"0","1","0"},{"0","0","1"}};
    const auto equivalent = executeAlgebraStructure(context, commutator);
    check(equivalent.at("entries")==json({"0","(-1)","0"}), "Commutator contraction has the wrong sign.");

    ScalarContext approximate;
    operation["tensor_arguments"][1][1]="approx(2.0)";
    bool rejected=false;
    try { executeAlgebraStructure(approximate,operation); }
    catch(const Error& error) { rejected=error.status==1; }
    check(rejected,"An approximate tensor argument was accepted as exact.");
}

void testZeroAndLimits() {
    auto operation = request("associator_tensor");
    operation["terms"].erase(6);
    ScalarContext context;
    const auto zero = executeAlgebraStructure(context, operation);
    check(zero.at("first_pair")=="zero" && zero.at("last_pair")=="zero",
          "An associative algebra must yield the zero associator.");
    operation["dimension"]=9;
    bool rejected=false;
    try { executeAlgebraStructure(context,operation); }
    catch(const Error& error) { rejected=error.status==7; }
    check(rejected,"A tensor outside the declared dimension limit was accepted.");
}
}

int main() {
    try {
        testTensors();
        testContractions();
        testZeroAndLimits();
        return 0;
    } catch(const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
