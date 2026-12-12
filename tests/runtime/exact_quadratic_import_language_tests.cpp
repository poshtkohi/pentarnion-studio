#include "runtime/interpreter.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string_view>

namespace {
namespace fs=std::filesystem;
using Json=nlohmann::json;

struct Fixture {
    fs::path root;
    Fixture() {
        std::random_device random;
        for(int retry=0;retry<12;++retry) {
            auto path=fs::temp_directory_path()/("penta-exact-import-"+std::to_string(random()));
            if(fs::create_directory(path)){root=std::move(path);return;}
        }
        throw std::runtime_error("Cannot create isolated exact-import fixtures.");
    }
    ~Fixture() {
        std::error_code ignored;
        // Every file comes from this fixture, and deletion is scoped to it.
        for(const char* name:{"canonical.json","changed.json","second.json","malformed.json","rational.json","floating.json","quadratic-roundtrip.pws"})
            fs::remove(root/name,ignored);
        fs::remove(root,ignored);
    }
    Fixture(const Fixture&)=delete;
    void write(const char* name,const Json& value) const {
        std::ofstream stream(root/name);
        stream << value.dump();
        if(!stream)throw std::runtime_error("Cannot write an exact algebra fixture.");
    }
};

Json second(std::string_view domain,Json coefficient,Json unit) {
    auto result=Json{{"format","StudioAlgebraDefinition"},{"version",1},{"name","One-dimensional control"},
        {"dimension",1},{"basis",{"e"}},{"coefficient_domain",domain},{"omitted_products","zero"},
        {"products",Json::array({Json{{"left",0},{"right",0},{"terms",Json::array({Json::array({0,coefficient})})}}})},
        {"unit",Json::array({unit})}};
    if(domain=="quadratic")result["field"]={{"radicand",2},{"embedding","positive_real"}};
    return result;
}

void run(const Fixture& fixtures,const fs::path& modules,std::string_view source,bool accepts=true) {
    penta::language::AnalysisOptions language;
    language.sourceDirectory=fixtures.root;
    penta::runtime::ExecutionOptions options;
    options.dataDirectory=fixtures.root;
    options.numericModuleDirectory=fs::absolute(modules);
    options.allowFigures=false;
    const auto result=penta::runtime::execute(source,language,options);
    if(accepts&&result.ok())return;
    if(!accepts&&!result.ok()&&std::any_of(result.analysis.diagnostics.begin(),result.analysis.diagnostics.end(),
        [](const auto& diagnostic){return diagnostic.code=="E2530";}))return;
    for(const auto& diagnostic:result.analysis.diagnostics)std::cerr<<diagnostic.code<<": "<<diagnostic.message<<'\n';
    for(const auto& diagnostic:result.runtimeDiagnostics)std::cerr<<diagnostic.code<<": "<<diagnostic.message<<'\n';
    throw std::runtime_error("Unexpected result from the exact algebra import path.");
}
}

int main(int argc,char** argv) {
    try {
        if(argc!=3)throw std::runtime_error("Pass a module directory and shipped gamma-1 table.");
        Fixture fixtures;
        const fs::path modules=std::u8string(reinterpret_cast<const char8_t*>(argv[1]));
        const fs::path tableFile=std::u8string(reinterpret_cast<const char8_t*>(argv[2]));
        std::ifstream canonicalFile(tableFile);
        if(!canonicalFile)throw std::runtime_error("Cannot open the shipped gamma-1 algebra table.");
        Json canonical;
        canonicalFile>>canonical;
        fixtures.write("canonical.json",canonical);
        bool edited=false;
        for(auto& item:canonical.at("products")) {
            if(item.at("left")==1&&item.at("right")==2) {
                for(auto& term:item.at("terms")) {
                    if(term.at(0)!=3)continue;
                    // The positive radical is unchanged at binary64 precision.
                    // The new rational part still alters the exact product.
                    term.at(1)=Json::array({"1/1208925819614629174706176","1/2"});
                    edited=true;
                }
            }
        }
        if(!edited)throw std::runtime_error("Cannot find the canonical i*j coefficient.");
        // The intentionally edited table need not preserve optional identities.
        canonical.erase("properties");
        fixtures.write("changed.json",canonical);
        fixtures.write("second.json",second("quadratic",Json::array({"0","1"}),Json::array({"0","1/2"})));
        fixtures.write("malformed.json",second("quadratic",Json::array({"0","1/0"}),Json::array({"0","1/2"})));
        fixtures.write("rational.json",second("rational","2","1/2"));
        fixtures.write("floating.json",second("floating",2.0,0.5));

        run(fixtures,modules,R"PENTA(
algebra A=import_algebra("canonical.json");
record meta=algebra_info(A);
assert(meta.coefficient_domain=="quadratic" && meta.radicand==2 && meta.embedding=="positive_real");
record checked=algebra_check_gamma1(A);
assert(checked.total==25 && checked.matches==25 && checked.mismatch_count==0);
element<A> product_ij=symexact(A.i*A.j);
element<A> left_bracket=symexact((A.i*A.j)*A.j);
element<A> right_bracket=symexact(A.i*(A.j*A.j));
assert(symzero(product_ij-symexact((A.k+A.ell)/sqrt(2)))=="proved");
assert(symzero(left_bracket-symexact((A.k-A.ell)/2))=="proved");
assert(symzero(right_bracket+symexact(A.i))=="proved");
assert(symzero(left_bracket-right_bracket)=="disproved");
assert(symoriginal(left_bracket)!=symoriginal(right_bracket));
syms tau real;
element<A> symbolic_product=symexact((tau*A.i)*A.j);
assert(symzero(symbolic_product-tau*product_ij)=="proved");
save("quadratic-roundtrip.pws","left_bracket");
left_bracket=symexact(A.i);
load("quadratic-roundtrip.pws","left_bracket");
assert(symzero(left_bracket-symexact((A.k-A.ell)/2))=="proved");
symbolic radical_a=symexact("sqrt(2)");
symbolic rational_b=symexact("14142135623730951/10000000000000000");
assert(evalf(radical_a)==evalf(rational_b));
assert(symzero(radical_a-rational_b)=="disproved");
assert(symzero(radical_a*radical_a-2)=="proved");

algebra edited=import_algebra("changed.json");
record changes=algebra_check_gamma1(edited);
assert(changes.matches==24 && changes.mismatch_count==1 && changes.pairs(2,3)==0);
assert(changes.mismatches=="i*j (k)");

algebra B=import_algebra("second.json");
element<B> ee=symexact(B.e*B.e);
assert(symzero(ee-symexact(sqrt(2)*B.e))=="proved");
element<B> plus_one=symexact(B.e+1);
assert(symzero(plus_one-symexact(B.e+(sqrt(2)/2)*B.e))=="proved");

algebra C=import_algebra("rational.json");
algebra D=import_algebra("floating.json");
assert(algebra_info(C).coefficient_domain=="rational" && algebra_info(D).coefficient_domain=="floating");
assert(coeff(C.e*C.e,0)==2 && coeff(D.e*D.e,0)==2);
)PENTA");
        run(fixtures,modules,R"PENTA(algebra invalid_table=import_algebra("malformed.json");)PENTA",false);
        std::cout<<"Exact quadratic public import, 25 independent canonical pairs, ordered brackets, exact near-collision, edited and legacy tables passed.\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}

