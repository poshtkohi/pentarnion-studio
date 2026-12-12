#include "modules/symbolic_polynomials.hpp"

#include <nlohmann/json.hpp>
#include <iostream>
#include <numbers>

namespace {
using namespace penta::symbolic::core;
using Json=nlohmann::json;

void check(bool okay,const char* diagnostic) {
    if(!okay)throw std::runtime_error(diagnostic);
}

Json run(ScalarContext& context,const char* expression,const char* lower,unsigned panels=128) {
    return executePolynomials(context,{{"entries",{expression}},{"variables",{"x"}},
        {"lower",lower},{"panels",panels}},"certify_improper_integral").value();
}

void regression() {
    ScalarContext exact;
    const auto translated=run(exact,"(x+2)/(x+1)^3","1/2");
    const auto a=exact.numeric(exact.parse(translated.at("entries")[0].get<std::string>())).real();
    const auto b=exact.numeric(exact.parse(translated.at("entries")[1].get<std::string>())).real();
    check(a<=8./9&&b>=8./9&&b-a<1e-5,"Improper integral lost the exact shifted half-line reference");
    ScalarContext curved;
    const auto area=run(curved,"1/(1+x^2)","0",512);
    const auto low=curved.numeric(curved.parse(area.at("entries")[0].get<std::string>())).real();
    const auto high=curved.numeric(curved.parse(area.at("entries")[1].get<std::string>())).real();
    check(area.at("evidence")=="interval_certified"&&low<std::numbers::pi/2&&high>std::numbers::pi/2&&
        high-low<1e-4,"Compactification failed to enclose a known nonpolynomial integral");
    ScalarContext cancelledPole;
    check(run(cancelledPole,"((x-1)/(x-1))/(1+x)^2","0").at("outcome")=="domain_pole_or_exclusion",
          "Cancellation erased an original source exclusion");
    ScalarContext interior;
    check(run(interior,"1/(x-1)^2","0").at("outcome")=="domain_pole_or_exclusion",
          "A repeated denominator root was missed");
    ScalarContext divergent;
    check(run(divergent,"-1/(1+x)","0").at("outcome")=="divergent_negative",
          "A nonintegrable rational tail was reported convergent");
    bool cancelled=false;
    ScalarContext aborted(false,[&](std::size_t){throw Error(6,"cancelled");});
    try{(void)run(aborted,"1/(1+x)^2","0");}
    catch(const Error& failure){cancelled=failure.status==6;}
    check(cancelled,"Improper quadrature ignored the shared work cancellation hook");
}
}

int main() {
    try{regression();return 0;}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}