#include "symbolic_flint.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using Json=nlohmann::json;
using Integer=boost::multiprecision::cpp_int;
using Rational=boost::multiprecision::cpp_rational;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeFlint;

void check(bool valid,const char* description) {
    if(!valid) throw std::runtime_error(description);
}

Json input(std::string function,Json lower,Json upper,unsigned steps=64) {
    return {{"variables",{"x"}},{"entries",{std::move(function)}},{"lower",std::move(lower)},
            {"upper",std::move(upper)},{"bits",192},{"bisections",steps}};
}

Json analyze(std::string function,Json lower,Json upper,unsigned steps=64) {
    ScalarContext context;
    return executeFlint(context,input(std::move(function),std::move(lower),std::move(upper),steps),"certify_root").value();
}

void roots() {
    const auto polynomial=analyze("x^2-2",1,2);
    check(polynomial.at("outcome")=="unique_root"&&polynomial.at("root_count")==1&&
          polynomial.at("verification")=="interval_certified"&&polynomial.at("derivative_sign")=="positive",
          "square-root bracket failed monotonic uniqueness");
    const auto& bracket=polynomial.at("root_bounds");
    const Rational lower(bracket.at(0).get<std::string>()),upper(bracket.at(1).get<std::string>());
    check(lower>0&&lower*lower<2&&upper*upper>2&&upper-lower<=Rational(1)/(Integer(1)<<64),
          "the returned rational square-root bracket failed independent exact substitution");
    ScalarContext replay;
    const auto again=executeFlint(replay,polynomial.at("input"),"certify_root");
    check(again->at("root_bounds")==bracket,"replaying saved exact operands changed the bracket");

    const auto exponential=analyze("exp(x)-2",Json::array({"0"}),Json::array({"1"}));
    check(exponential.at("outcome")=="unique_root"&&exponential.at("derivative_sign")=="positive"&&
          exponential.at("refinements")==64,"the elementary exponential root did not certify");
    const auto exact=analyze("x-1/2",0,1);
    check(exact.at("root_bounds")==Json({"1/2","1/2"})&&exact.at("outcome")=="unique_root",
          "a midpoint that is an exact root did not yield a point bracket");
    const auto rationalEndpoint=analyze("x-1/3","1/3",1);
    check(rationalEndpoint.at("root_bounds")==Json({"1/3","1/3"})&&rationalEndpoint.at("outcome")=="unique_root",
          "exact substitution did not establish a non-dyadic rational endpoint root");
    const auto singleton=analyze("sin(x)",0,0);
    check(singleton.at("outcome")=="unique_root"&&singleton.at("proof")=="exact_endpoint",
          "a closed singleton with an exact root was not certified");
}

Rational quadratureBound(const Json& bound) {
    Rational value(bound.at("mantissa").get<std::string>());
    const auto shift=std::stoi(bound.at("exponent2").get<std::string>());
    if(shift<0)value/=Integer(1)<<static_cast<unsigned>(-shift);
    else value*=Integer(1)<<static_cast<unsigned>(shift);
    return value;
}

Json integrate(std::string expression,Json left,Json right,std::string tolerance="1/80000") {
    ScalarContext context;
    auto request=input(std::move(expression),std::move(left),std::move(right));
    request.erase("bisections");
    request["panels"]=128;
    request["tolerance"]=std::move(tolerance);
    return executeFlint(context,request,"certify_integral").value();
}

void quadrature() {
    const auto polynomial=integrate("x^2",0,1);
    check(polynomial.at("outcome")=="enclosed"&&polynomial.at("verification")=="interval_certified"&&
          polynomial.at("midpoint_panels")==128,"smooth polynomial quadrature did not meet the width target");
    const auto enclosure=polynomial.at("bounds");
    const auto low=quadratureBound(enclosure.at(0)),high=quadratureBound(enclosure.at(1));
    check(low<=Rational(1)/3&&Rational(1)/3<=high&&high-low<Rational(1)/80000,
          "polynomial quadrature bounds missed the exact integral");
    const auto reversed=integrate("x^2",1,0);
    check(quadratureBound(reversed.at("bounds").at(0))==-high&&
          quadratureBound(reversed.at("bounds").at(1))==-low,"reversing the bounds lost the orientation");
    const auto absolute=integrate("abs(x)",-1,1);
    check(absolute.at("evidence")=="interval_certified"&&absolute.at("midpoint_panels")==0&&
          quadratureBound(absolute.at("bounds").at(0))<=1&&quadratureBound(absolute.at("bounds").at(1))>=1,
          "range enclosure did not handle an absolutely integrable nonsmooth term");
    const auto tooTight=integrate("x^2",0,1,"1/1000000000000");
    check(tooTight.at("outcome")=="enclosed_width_not_met"&&tooTight.contains("entries"),
          "a missed accuracy goal discarded still-valid certified bounds");
    for(const auto* expression:{"1/x","x/x","log(x)"}) {
        const auto invalid=integrate(expression,-1,1);
        check(invalid.at("outcome")=="inconclusive"&&!invalid.contains("entries"),
              "quadrature did not guard an undefined real integrand");
    }
    const auto zero=integrate("exp(x)",0,0);
    check(zero.at("outcome")=="enclosed"&&quadratureBound(zero.at("bounds").at(0))==0&&
          quadratureBound(zero.at("bounds").at(1))==0,"degenerate proper integral should enclose exact zero");
}

void partialAndExclusion() {
    const auto excluded=analyze("x^2+1",-1,1);
    check(excluded.at("outcome")=="excluded"&&excluded.at("root_count")==0&&
          excluded.at("verification")=="interval_certified"&&!excluded.contains("entries"),
          "verified exclusion must not be reported as an unknown interval");
    const auto monotone=analyze("x*(x-1)+1","3/4","5");
    check(monotone.at("outcome")=="excluded"&&monotone.at("proof")=="monotone_equal_endpoint_signs",
          "the derivative proof did not exclude zero from a wider natural range");
    const auto signChange=analyze("x^3-x",-2,2);
    check(signChange.at("outcome")=="at_least_one_root"&&signChange.at("minimum_roots")==1&&
          signChange.at("verification")=="interval_certified"&&signChange.at("root_count")==-1,
          "a genuine sign change without monotonicity was presented as unique");
    const auto endpoints=analyze("(x-1)*(x-5)",1,5);
    check(endpoints.at("outcome")=="multiple_endpoint_roots"&&endpoints.at("minimum_roots")==2&&
          endpoints.at("root_count")==-1,"two distinct exact endpoints were not counted separately");
    const auto tangency=analyze("x^2",-1,1);
    check(tangency.at("outcome")=="inconclusive"&&tangency.at("verification")=="unchecked",
          "an ambiguous tangent enclosure was incorrectly marked root-free");
    for(const auto* formula:{"1/x","x/x"}) {
        const auto pole=analyze(formula,-1,1);
        check(pole.at("outcome")=="inconclusive"&&pole.at("verification")=="unchecked"&&
              !pole.at("input").at("conditions").empty()&&!pole.contains("entries"),
              "a singular denominator or its cancelled guard was lost");
    }
}

void invalid() {
    bool rejected=false;
    try { (void)analyze("x",2,1); }
    catch(const Error& error) { rejected=error.status==1; }
    check(rejected,"reversed exact bounds were accepted");
    rejected=false;
    try { (void)analyze("x",0.5,1); }
    catch(const Error& error) { rejected=error.status==1; }
    check(rejected,"a binary64 bound was presented as an exact rational interval");
    ScalarContext cancelled(false,[](std::size_t){throw Error(6,"stop");});
    rejected=false;
    try { (void)executeFlint(cancelled,input("exp(x)-2",0,1),"certify_root"); }
    catch(const Error& error) { rejected=error.status==6; }
    check(rejected,"scalar root verification did not propagate cancellation");
}
}

int main() {
    try {
        roots();
        quadrature();
        partialAndExclusion();
        invalid();
        std::cout<<"Verified Arb scalar root existence, uniqueness, exclusion and unresolved intervals.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
