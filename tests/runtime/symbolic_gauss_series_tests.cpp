#include "symbolic_gauss_series.hpp"
#include "symbolic_hypergeometric_series.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using nlohmann::json;
using namespace penta::symbolic::core;

void check(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}

json series(std::initializer_list<const char*> args,std::size_t order) {
    ScalarContext context;
    return gauss_series::execute(context,{{"entries",args},{"order",order}});
}

void regularAndTerminating() {
    const auto complete=series({"1/2","1/2","1"},4);
    check(complete.at("outcome")=="regular_truncation"&&complete.at("verified_orders")==4&&
          complete.at("verification")=="exact_residual_verified"&&complete.at("columns")==1&&
          complete.at("entries")==json({"1","(1/4)","(9/64)","(25/256)","(1225/16384)"}),
          "the known elliptic Gauss normalization gave wrong coefficients");
    const auto finite=series({"-2","1","1"},5);
    check(finite.at("outcome")=="terminating_polynomial"&&finite.at("polynomial_degree")==2&&
          finite.at("entries")==json({"1","(-2)","1","0","0","0"}),
          "terminating Gauss polynomial (1-z)^2 failed exact verification");
    const auto shallow=series({"-3","1","1"},1);
    check(shallow.at("outcome")=="regular_truncation"&&shallow.at("polynomial_degree")==-1,
          "a truncated prefix was presented as a full terminating polynomial");
}

void resonance() {
    const auto family=series({"0","1","0"},4);
    check(family.at("outcome")=="resonant_family"&&family.at("resonance_index")==0&&
          family.at("free_starts_at")==1&&family.at("polynomial_degree")==0&&
          family.at("entries")==json({"1","0","0","1","0","1","0","1","0","1"}),
          "compatible zero denominator did not expose independent free continuation");
    const auto later=series({"-1","2","-2"},4);
    check(later.at("resonance_index")==2&&later.at("free_starts_at")==3&&later.at("polynomial_degree")==1&&
          later.at("entries")==json({"1","0","1","0","0","0","0","1","0","(5/2)"}),
          "pre-resonance termination did not free the correct next coefficient");
    const auto atDenominator=series({"-2","1","-2"},3);
    check(atDenominator.at("outcome")=="resonant_family"&&atDenominator.at("polynomial_degree")==2,
          "termination exactly at the singular coefficient equation was not recognized");
    const auto finiteBoth=series({"-1","-4","-2"},6);
    check(finiteBoth.at("polynomial_degree")==1&&finiteBoth.at("free_polynomial_degree")==4,
          "a terminating free direction did not receive an exact degree certificate");
    const auto shallow=series({"-1","2","-2"},1);
    check(shallow.at("verified_orders")==3&&shallow.at("free_starts_at")==3&&shallow.at("rows")==2,
          "compatibility beyond the requested display order was not verified");
    const auto obstruction=series({"-3","1","-2"},1);
    check(obstruction.at("outcome")=="resonant_obstruction"&&obstruction.at("verification")=="exact_obstruction_verified"&&
          obstruction.at("resonance_index")==2&&obstruction.at("compatibility_residual")!="0"&&
          !obstruction.contains("entries"),
          "a nonzero normalization obstruction was reported as a finite valid series");
}

json general(std::initializer_list<const char*> upper,std::initializer_list<const char*> lower,std::size_t order) {
    ScalarContext context;
    return hypergeometric_series::execute(context,
        {{"upper",std::vector<std::string>(upper.begin(),upper.end())},{"lower",std::vector<std::string>(lower.begin(),lower.end())},{"order",order}});
}

void generalRegularAndFinite() {
    const auto exponential=general({},{},4);
    check(exponential.at("entries")==json({"1","1","(1/2)","(1/6)","(1/24)"}) &&
          exponential.at("convergence")=="entire", "0F0 did not reproduce the exponential series");
    const auto dilogarithm=general({"1","1","1"},{"2","2"},3);
    check(dilogarithm.at("entries")==json({"1","(1/4)","(1/9)","(1/16)"}) &&
          dilogarithm.at("convergence")=="unit_disk", "3F2 did not reproduce the shifted dilogarithm series");
    const auto formal=general({"1","1"},{},4);
    check(formal.at("entries")==json({"1","1","2","6","24"}) &&
          formal.at("convergence")=="divergent_formal", "2F0 convergence was not distinguished from a Taylor function");
    const auto finite=general({"-2","1"},{},4);
    check(finite.at("outcome")=="terminating_polynomial" && finite.at("polynomial_degree")==2 &&
          finite.at("convergence")=="polynomial" && finite.at("entries")==json({"1","(-2)","2","0","0"}),
          "a terminating 2F0 input was not classified and verified as a polynomial");
    const auto same=general({"1/2","1/2"},{"1"},4);
    check(same.at("entries")==series({"1/2","1/2","1"},4).at("entries"),
          "generalized recurrence diverged from independently assembled Gauss coefficients");
}

void generalMultipleResonances() {
    const auto constrained=general({"0"},{"0","-2"},4);
    check(constrained.at("outcome")=="resonant_family" && constrained.at("resonance_count")==2 &&
          constrained.at("free_count")==1 && constrained.at("free_starts")==json({3}) &&
          constrained.at("eliminated_free_directions").at(0).at("start")==1 &&
          constrained.at("eliminated_free_directions").at(0).at("at_order")==2,
          "a later resonance failed to constrain an earlier free seed");
    const auto both=general({"0","-1","-3"},{"0","-2"},5);
    check(both.at("free_count")==2 && both.at("free_starts")==json({1,3}) &&
          both.at("free_polynomial_degrees")==json({1,3}) &&
          both.at("convergence")=="polynomial" && both.at("eliminated_free_directions").empty(),
          "independent finite directions were lost at compatible resonances");
    const auto repeated=general({"0"},{"0","0"},3);
    check(repeated.at("resonance_count")==1 && repeated.at("free_count")==1 &&
          repeated.at("free_starts")==json({1}), "repeated lower parameters were counted as duplicate free seeds");
    const auto obstruction=general({"1"},{"-2","-4"},1);
    check(obstruction.at("outcome")=="resonant_obstruction" && obstruction.at("obstruction_index")==2 &&
          obstruction.at("convergence")=="no_normalized_series" && obstruction.at("compatibility_residual")!="0" &&
          !obstruction.contains("entries"), "a normalization obstruction beyond the requested prefix went undetected");
    const auto shallow=general({"0"},{"0","-3"},0);
    check(shallow.at("rows")==1 && shallow.at("columns")==2 && shallow.at("verified_orders")==4 &&
          shallow.at("entries")==json({"1","0"}), "display order incorrectly truncated resonance analysis");
}

void generalInputValidation() {
    const auto rejected=[](std::initializer_list<const char*> upper,std::initializer_list<const char*> lower,
                           std::size_t order,int status) {
        try { (void)general(upper,lower,order); }
        catch (const Error& error) { return error.status==status; }
        return false;
    };
    check(rejected({"1","2","3","4","5","6","7"},{},0,1),"too many upper parameters were accepted");
    check(rejected({"1"},{"-128"},0,7),"an unsupported lower resonance index passed its bound");
    check(rejected({"sqrt(2)"},{},3,1),"a nonrational parameter was silently accepted");
    check(rejected({"t/t"},{},3,1),"cancellation silently discarded an unresolved parameter domain");
    check(rejected({}, {},129,1),"the series exceeded the public order limit");
}

void inputValidation() {
    const auto rejected=[](std::initializer_list<const char*> arguments,std::size_t order,int status) {
        try { (void)series(arguments,order); }
        catch(const Error& error) { return error.status==status; }
        return false;
    };
    check(rejected({"1","1","-128"},1,7),"resonance index bound was not applied");
    check(rejected({"1","1","1"},129,1),"series order bound was not applied");
    check(rejected({"1","sqrt(2)","1"},2,1),"a nonrational parameter passed the rational recurrence");
    check(rejected({"1","x/x","1"},2,1),"an unresolved parameter domain was discarded");
    ScalarContext stopped(false,[](std::size_t){throw Error(6,"cancelled");});
    bool cancelled=false;
    try { (void)gauss_series::execute(stopped,{{"entries",{"1","1","1"}},{"order",4}}); }
    catch(const Error& error) { cancelled=error.status==6; }
    check(cancelled,"Gauss series did not honor host cancellation");
}
}

int main() {
    try {
        regularAndTerminating();
        resonance();
        inputValidation();
        generalRegularAndFinite();
        generalMultipleResonances();
        generalInputValidation();
        std::cout<<"Verified exact Gauss and generalized hypergeometric coefficients, convergence classes and resonances.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
