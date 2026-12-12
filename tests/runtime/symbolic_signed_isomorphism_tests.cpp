#include "symbolic_core.hpp"
#include "symbolic_structure.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeAlgebraStructure;
using nlohmann::json;

void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}

json unitalTable(const char* name,int constant,int linear) {
    return {{"algebra_id",name},{"coefficient_domain","rational"},{"dimension",2},
        {"unit",{"1","0"}},{"terms",{{0,0,0,1},{0,1,1,1},{1,0,1,1},{1,1,0,constant},{1,1,1,linear}}}};
}

json request(json source,json target) {
    return {{"operation_name","search_isomorphism"},{"search_scope","signed_permutation"},
        {"source",std::move(source)},{"target",std::move(target)}};
}

json run(const json& input) {
    ScalarContext context;
    return executeAlgebraStructure(context,input);
}

void certificates() {
    auto input = request(unitalTable("positive",1,1),unitalTable("negative",1,-1));
    auto result = run(input);
    require(result.at("outcome") == "certified_isomorphism" && result.at("products_verified") == 4 &&
            result.at("unit_check") == "both_declared_units_checked" &&
            result.at("entries") == json({"1","0","0","(-1)"}), "A sign reversal was not correctly certified.");

    input["max_nodes"] = 1;
    result = run(input);
    require(result.at("execution") == "partial" && result.at("outcome") == "search_limit" &&
            result.at("tested_nodes") == 1 && !result.contains("entries"),
            "A search that used its last node was incorrectly reported as exhaustive.");

    input.erase("max_nodes");
    input["target"] = unitalTable("shifted",-1,3);
    result = run(input);
    require(result.at("outcome") == "no_signed_permutation_isomorphism" &&
            result.at("verification") == "exact_finite_search_exhausted" &&
            result.at("coverage") == "complete_within_signed_permutations" &&
            !result.contains("entries"), "Exhaustion lacked scope-specific evidence.");
    input["operation_name"] = "verify_isomorphism";
    input["point"] = {"1","-1","0","1"};
    require(run(input).at("outcome") == "certified_isomorphism",
            "The checked counterexample should be isomorphic under a nonsigned change of basis.");
}

void rationalClassification() {
    auto input=request(unitalTable("source",1,1),unitalTable("shifted",-1,3));
    input["search_scope"]="rational_unital_2d";
    const auto shifted=run(input);
    require(shifted.at("outcome")=="certified_isomorphism"&&shifted.at("products_verified")==4&&
            shifted.at("entries")==json({"1","(-1)","0","1"})&&
            shifted.at("coverage")=="all_rational_linear_isomorphisms"&&
            shifted.at("square_ratio")=="1",
            "The exact classification missed a nonsigned change of generator.");

    input["source"]=unitalTable("sqrt2",2,0);
    input["target"]={{"dimension",2},{"algebra_id","mixed-basis"},{"coefficient_domain","rational"},
        {"unit",nullptr},{"terms",{{0,0,0,"5/2"},{0,0,1,"1/2"},{0,1,0,"-1/2"},{0,1,1,"-1/2"},
            {1,0,0,"-1/2"},{1,0,1,"-1/2"},{1,1,0,"1/2"},{1,1,1,"5/2"}}}};
    const auto mixed=run(input);
    auto verification=input;
    verification["operation_name"]="verify_isomorphism";
    verification["point"]=mixed.at("entries");
    require(mixed.at("outcome")=="certified_isomorphism"&&
            mixed.at("unit_check")=="both_declared_units_checked"&&
            mixed.at("source_square")=="2"&&mixed.at("target_square")=="2"&&
            run(verification).at("outcome")=="certified_isomorphism",
            "Unit recovery or independent verification in a dense basis failed.");

    input["target"]=unitalTable("scaled",8,0);
    require(run(input).at("generator_scale")=="1/2","The rational scale was not recovered.");
    input["source"]=unitalTable("negative", -2,0);
    input["target"]=unitalTable("negative-scaled",-8,0);
    require(run(input).at("generator_scale")=="1/2","Equal negative square classes were rejected.");

    input["target"]=unitalTable("positive",2,0);
    auto no=run(input);
    require(no.at("outcome")=="no_rational_isomorphism"&&
            no.at("obstruction")=="opposite_square_signs"&&no.at("square_ratio")=="-1"&&
            !no.contains("entries"), "Opposite square signs must rule out all rational maps.");
    input["source"]=unitalTable("split",1,0);
    no=run(input);
    require(no.at("obstruction")=="nonsquare_ratio"&&no.at("square_ratio")=="1/2"&&
            no.at("verification")=="exact_square_class_obstruction",
            "A nonsquare denominator must rule out all rational maps.");

    input["source"]=unitalTable("dual",0,0);
    require(run(input).at("obstruction")=="zero_square_mismatch","The zero square case was not distinguished.");
    input["target"]=unitalTable("shifted-dual",-9,6);
    require(run(input).at("entries")==json({"1","(-3)","0","1"}),
            "Two zero-square algebras with differently shifted generators should be isomorphic.");
    input["target"]["terms"]=json::array();
    input["target"]["unit"]=nullptr;
    bool rejected=false;
    try { (void)run(input); }
    catch(const Error& error) { rejected=error.status==1; }
    require(rejected,"A nonunital table was admitted to the unital classification scope.");
}

using SmallTable = std::array<int,27>;

std::size_t index(std::size_t left,std::size_t right,std::size_t output) {
    return (left*3+right)*3+output;
}

json table(const SmallTable& coefficients) {
    json terms = json::array();
    for(std::size_t left=0;left<3;++left)
        for(std::size_t right=0;right<3;++right)
            for(std::size_t output=0;output<3;++output)
                if(const auto coefficient = coefficients[index(left,right,output)]; coefficient != 0)
                    terms.push_back({left,right,output,coefficient});
    return {{"dimension",3},{"terms",std::move(terms)},{"algebra_id","3d-rational"},
        {"coefficient_domain","rational"},{"unit",nullptr}};
}

bool bruteForce(const SmallTable& source, const SmallTable& target) {
    std::array<std::size_t,3> permutation{0,1,2};
    do {
        for(int signs=0;signs<8;++signs) {
            const auto sign=[&](std::size_t i) {return signs&(1<<i)?-1:1;};
            bool valid=true;
            for(std::size_t a=0;a<3;++a)
                for(std::size_t b=0;b<3;++b)
                    for(std::size_t c=0;c<3;++c)
                        valid=valid && sign(c)*source[index(a,b,c)] ==
                            sign(a)*sign(b)*target[index(permutation[a],permutation[b],permutation[c])];
            if(valid)return true;
        }
    } while(std::next_permutation(permutation.begin(),permutation.end()));
    return false;
}

void compareSearchToBruteForce() {
    std::uint32_t state=0xad0a54d1u;
    const auto number=[&]() {
        state=state*1664525u+1013904223u;
        return static_cast<int>((state>>20)%5)-2;
    };
    for(int iteration=0;iteration<48;++iteration) {
        SmallTable source{},target{};
        for(auto& coefficient:source) coefficient=number();
        if(iteration%2==0) {
            for(auto& coefficient:target) coefficient=number();
        } else {
            const std::array<std::size_t,3> permutation{2,0,1};
            const std::array<int,3> sign{-1,1,-1};
            for(std::size_t a=0;a<3;++a)
                for(std::size_t b=0;b<3;++b)
                    for(std::size_t c=0;c<3;++c)
                        target[index(permutation[a],permutation[b],permutation[c])]=sign[a]*sign[b]*sign[c]*source[index(a,b,c)];
        }
        const auto result=run(request(table(source),table(target)));
        require(result.at("execution")=="completed" &&
                (result.at("outcome")=="certified_isomorphism") == bruteForce(source,target),
                "The pruned search disagrees with unpruned signed permutations.");
    }
}

void rejectedCases() {
    auto input=request(unitalTable("positive",1,1),unitalTable("negative",1,-1));
    input["max_nodes"]=0;
    bool rejected=false;
    try { (void)run(input); }
    catch(const Error& error) { rejected=error.status==1; }
    require(rejected,"An invalid node budget was accepted.");

    input.erase("max_nodes");
    input["target"]["unit"]={"0","1"};
    rejected=false;
    try { (void)run(input); }
    catch(const Error& error) { rejected=error.status==1; }
    require(rejected,"Malformed rational unit data was accepted.");

    ScalarContext cancelled(false,[](std::size_t){throw Error(6,"cancelled by host");});
    rejected=false;
    try { (void)executeAlgebraStructure(cancelled,request(unitalTable("a",1,1),unitalTable("b",1,-1))); }
    catch(const Error& error) { rejected=error.status==6; }
    require(rejected,"Cancellation did not propagate.");
}
}

int main() {
    try {
        certificates();
        rationalClassification();
        compareSearchToBruteForce();
        rejectedCases();
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
