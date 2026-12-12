#pragma once

#include "symbolic_core.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>
#include <charconv>
#include <cstdint>

namespace penta::symbolic::core {
inline nlohmann::json rationalApproximation(ScalarContext& context, const Expr& value,
                                            std::int64_t maximumDenominator) {
    using Integer = boost::multiprecision::cpp_int;
    using Rational = boost::multiprecision::cpp_rational;
    if (maximumDenominator < 1 || maximumDenominator > 1000000000)
        throw Error(1, "The denominator limit must lie between 1 and 1000000000.");
    if (context.complex() || !context.conditions().empty())
        throw Error(1, "Rational approximation requires a real scalar without unresolved conditions.");

    const auto fractionFromGraph=[](const nlohmann::json& graph) {
        return Rational(Integer(graph.at("numerator").get<std::string>())) /
               Integer(graph.at("denominator").get<std::string>());
    };
    const auto graph=expressionGraph(context,value);
    const auto kind=graph.at("kind").get<std::string>();
    Rational input;
    std::string inputKind;
    if (kind=="rational") {
        input=fractionFromGraph(graph);
        inputKind=context.approximate()?"rational_with_approximate_provenance":"exact_rational";
    } else if (kind=="approximate" && graph.contains("significand")) {
        const auto exponent=graph.at("exponent").get<int>();
        if (exponent<=-16384 || exponent>=16384)
            throw Error(7, "The stored point exceeds the exact fraction exponent allowance.");
        input=Rational(Integer(graph.at("significand").get<std::string>()));
        if (exponent<0) input/=(Integer(1)<<-exponent);
        else input*=(Integer(1)<<exponent);
        inputKind="stored_mpfr";
    } else if (kind=="approximate") {
        const auto& text=graph.at("value").get_ref<const std::string&>();
        double stored=0;
        const auto parsed=std::from_chars(text.data(),text.data()+text.size(),stored);
        if (parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size())
            throw Error(4,"Cannot recover the stored binary64 operand.");
        input=fractionFromGraph(expressionGraph(context,context.storedBinary64(stored)));
        inputKind="stored_binary64";
    } else {
        throw Error(1, "Rational approximation requires an exact rational or a stored finite point. Use vpa for closed irrational expressions.");
    }
    const auto exactSource=[&](const Rational& fraction) {
        // The exact scalar constructor also enforces the shared coefficient budget.
        return context.source(context.rational(numerator(fraction).str()+"/"+denominator(fraction).str()));
    };
    const auto inputSource=exactSource(input);
    const Rational magnitude=boost::multiprecision::abs(input);
    Rational best=magnitude;
    if (denominator(magnitude)>maximumDenominator) {
        // At the first denominator overflow, the convergent and the boundary
        // semiconvergent are the two possible nearest bounds.
        struct Fraction { Integer p; Integer q; };
        Fraction previous{0,1}, current{1,0};
        Integer n=numerator(magnitude), d=denominator(magnitude);
        while (d!=0) {
            context.tick(32);
            const Integer quotient=n/d;
            const Integer nextDenominator=previous.q+quotient*current.q;
            if (nextDenominator>maximumDenominator) break;
            const Integer remainder=n%d;
            auto next=Fraction{previous.p+quotient*current.p,nextDenominator};
            previous=std::move(current);
            current=std::move(next);
            n=std::move(d);
            d=remainder;
        }
        const Integer scale=(maximumDenominator-previous.q)/current.q;
        const Fraction boundary{previous.p+scale*current.p,previous.q+scale*current.q};
        const Rational left=Rational(current.p)/current.q;
        const Rational right=Rational(boundary.p)/boundary.q;
        const Rational leftError=boost::multiprecision::abs(magnitude-left);
        const Rational rightError=boost::multiprecision::abs(magnitude-right);
        const bool preferRight=rightError<leftError ||
            (rightError==leftError && (boundary.q<current.q || (boundary.q==current.q && right<left)));
        best=preferRight?right:left;
    }
    if (input<0) best=-best;
    const Rational error=boost::multiprecision::abs(best-input);
    return {{"entries",{exactSource(best)}},{"input_value",inputSource},
            {"absolute_error",exactSource(error)},{"input_kind",inputKind},
            {"exact_for_input",error==0},{"denominator",denominator(best).convert_to<std::int64_t>()}};
}
}
