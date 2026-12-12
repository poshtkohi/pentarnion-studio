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
    const Json source={{"algebra_id","upper"},{"coefficient_domain","rational"},{"dimension",3},
        {"unit",{"1","0","1"}},{"terms",{{0,0,0,"1"},{0,1,1,"1"},{1,2,1,"1"},{2,2,2,"1"}}}};
    auto target=source;
    target["algebra_id"]="upper-opposite";
    for(auto& term:target.at("terms")) std::swap(term[0],term[1]);
    return {{"operation_name","verify_isomorphism"},{"source",source},{"target",target},
            {"point",{"0","0","1","0","1","0","1","0","0"}}};
}

Json evaluate(const Json& input) {
    ScalarContext context;
    return executeAlgebraStructure(context,input);
}

void certificates() {
    const auto input=request();
    const auto result=evaluate(input);
    check(result.at("outcome")=="certified_isomorphism"&&result.at("verification")=="exact_residual_verified"&&
          result.at("certificate_kind")=="algebra_isomorphism"&&result.at("invertible")==true&&
          result.at("products_verified")==9&&result.at("source_algebra_id")=="upper"&&
          result.at("target_algebra_id")=="upper-opposite"&&result.at("determinant")=="(-1)",
          "the ordered isomorphism did not verify");
    check(result.at("unit_check")=="both_declared_units_checked"&&
          result.at("inverse").at("entries")==input.at("point")&&result.at("entries")==input.at("point"),
          "exact map, inverse and unit evidence were not retained");
    auto noUnit=input;
    noUnit["target"]["unit"]=nullptr;
    check(evaluate(noUnit).at("unit_check")=="transported_source_unit_checked",
          "the source unit was not transported to an undeclared target unit");
    noUnit=input;
    noUnit["source"].erase("unit");
    check(evaluate(noUnit).at("unit_check")=="transported_target_unit_checked",
          "the target unit was not transported back to the source");
}

void counterexamples() {
    auto input=request();
    input["point"]={"1","0","0","0","1","0","0","0","1"};
    auto failure=evaluate(input);
    check(failure.at("outcome")=="candidate_not_multiplicative"&&failure.at("invertible")==true&&
          failure.at("first_failed_left")==1&&failure.at("first_failed_right")==2&&
          failure.at("witness").at("entries")==Json({"0","1","0"})&&!failure.contains("entries"),
          "the candidate result lost its earliest exact ordered residual");
    input["point"][0]="0";
    failure=evaluate(input);
    check(failure.at("outcome")=="singular_candidate"&&failure.at("determinant")=="0"&&!failure.contains("inverse"),
          "a singular map was not distinguished from multiplication failure");
    input["target"]={{"algebra_id","scalar-rational"},{"coefficient_domain","rational"},
                     {"dimension",1},{"terms",{{0,0,0,"1"}}},{"unit",{"1"}}};
    check(evaluate(input).at("verification")=="exact_dimension_obstruction",
          "different algebra dimensions did not report an exact obstruction");

    const auto rejected=[](const Json& input,int status) {
        try { (void)evaluate(input); }
        catch(const Error& error) { return error.status==status; }
        return false;
    };
    input=request();
    input["target"]["unit"]={"1","0","0"};
    check(rejected(input,1),"incorrect unit metadata was certifiable");
    input=request();
    input["target"]["coefficient_domain"]="floating";
    check(rejected(input,1),"floating input was accepted as an exact rational algebra");
    input=request();
    input["point"][0]="sqrt(2)";
    check(rejected(input,1),"a nonrational map was accepted by the rational isomorphism adapter");
    ScalarContext cancelled(false,[](std::size_t){throw Error(6,"cancelled");});
    bool stopped=false;
    try { (void)executeAlgebraStructure(cancelled,request()); }
    catch(const Error& error) { stopped=error.status==6; }
    check(stopped,"has no cancellation propagation");
}
}

int main() {
    try {
        certificates();
        counterexamples();
        std::cout<<"Verified isomorphism, inverse, ordered products, units and exact counterexamples.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
