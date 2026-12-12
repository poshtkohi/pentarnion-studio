#pragma once

#include "symbolic_quadratic_field.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace penta::symbolic::core::gauss_series {

using quadratic_field::Rational;
using quadratic_field::checkCoefficient;
using quadratic_field::rationalFromGraph;
using Json=nlohmann::json;
using Coefficients=std::vector<Rational>;

inline constexpr std::size_t maximumOrder=128;

inline std::optional<quadratic_field::Integer> nonpositiveIntegerIndex(const Rational& value) {
    if(value>0||denominator(value)!=1) return {};
    return -numerator(value);
}

inline int finiteDegree(const Rational& a,const Rational& b,std::size_t start,std::size_t order) {
    int degree=-1;
    for(const auto& parameter:{a,b}) {
        const auto index=nonpositiveIntegerIndex(parameter);
        if(!index||*index<start||*index>order) continue;
        const int candidate=index->convert_to<int>();
        if(degree<0||candidate<degree) degree=candidate;
    }
    return degree;
}

inline Rational residual(ScalarContext& context,const Coefficients& series,std::size_t order,
                         const Rational& a,const Rational& b,const Rational& c) {
    // Extract [z^order] directly from z(1-z)y''+[c-(a+b+1)z]y'-a*b*y.
    // Independent assembly also applies at a singular recurrence denominator.
    context.tick(16);
    const auto value=[&](std::size_t index)->Rational {
        return index<series.size()?series[index]:Rational(0);
    };
    const auto first=[&](std::size_t index)->Rational { return Rational(index+1)*value(index+1); };
    const auto second=[&](std::size_t index)->Rational {
        return Rational(index+1)*Rational(index+2)*value(index+2);
    };
    Rational result=c*first(order)-a*b*value(order);
    if(order>=1) result+=second(order-1)-(a+b+1)*first(order-1);
    if(order>=2) result-=second(order-2);
    checkCoefficient(result);
    return result;
}

inline void verify(ScalarContext& context,const Coefficients& series,std::size_t count,
                   const Rational& a,const Rational& b,const Rational& c) {
    for(std::size_t order=0;order<count;++order)
        if(residual(context,series,order,a,b,c)!=0)
            throw Error(4,"The exact Gauss series failed independent verification in its differential equation.");
}

inline void verifyTerminating(ScalarContext& context,const Coefficients& series,int degree,
                               const Rational& a,const Rational& b,const Rational& c) {
    if(degree<0) return;
    const auto width=static_cast<std::size_t>(degree)+1;
    for(std::size_t i=width;i<series.size();++i)
        if(series[i]!=0) throw Error(4,"An expected terminating Gauss series has a nonzero tail.");
    verify(context,Coefficients(series.begin(),series.begin()+static_cast<std::ptrdiff_t>(width)),
           width,a,b,c);
}

inline Json execute(ScalarContext& context,const Json& request) {
    const auto& supplied=request.at("entries");
    if(context.complex()||context.approximate()||!supplied.is_array()||supplied.size()!=3)
        throw Error(1,"An exact Gauss Taylor series requires three exact rational parameters a, b and c.");
    if(request.contains("order")&&!request.at("order").is_number_integer())
        throw Error(1,"Gauss Taylor order must be an exact integer.");
    const auto order=request.value("order",std::size_t{16});
    if(order>maximumOrder) throw Error(1,"Gauss Taylor order must be from 0 to 128.");
    std::array<Rational,3> parameters;
    for(std::size_t i=0;i<parameters.size();++i)
        parameters[i]=rationalFromGraph(expressionGraph(context,quadratic_field::parseExact(context,supplied.at(i))));
    if(!context.conditions().empty()||context.approximate())
        throw Error(1,"Gauss parameters must be closed exact rationals with resolved domain conditions.");
    const auto& [a,b,c]=parameters;
    const auto deletedDenominator=nonpositiveIntegerIndex(c);
    if(deletedDenominator&&*deletedDenominator>=maximumOrder)
        throw Error(7,"The supported resonant Gauss index is from 0 to 127.");
    const auto resonance=deletedDenominator?std::optional<std::size_t>(deletedDenominator->convert_to<std::size_t>()):
        std::nullopt;
    const auto top=resonance?std::max(order,*resonance+1):order;
    Coefficients particular(top+1),free(top+1);
    particular[0]=1;
    Json report{{"execution","completed"},{"representation","exact_gauss_taylor_recurrence"},
        {"coverage","normalized_Taylor_at_zero"},{"evidence","exact_identity_checked"},{"conditions",Json::array()},
        {"certificate_version",1},{"series_variable","z"},{"order",order},
        {"parameters",{{"a",a.str()},{"b",b.str()},{"c",c.str()}}},
        {"equation","z*(1-z)*y''+(c-(a+b+1)*z)*y'-a*b*y=0"},
        {"recurrence","(n+1)*(n+c)*u[n+1]=(n+a)*(n+b)*u[n]"},
        {"normalized_initial_value","1"},{"resonance_index",resonance?static_cast<int>(*resonance):-1},
        {"free_starts_at",-1},{"polynomial_degree",-1},{"free_polynomial_degree",-1}};

    for(std::size_t n=0;n<top;++n) {
        context.tick(16);
        const Rational numerator=(Rational(n)+a)*(Rational(n)+b);
        const Rational denominator=Rational(n+1)*(Rational(n)+c);
        if(denominator==0) {
            const Rational rhs=numerator*particular[n];
            if(rhs!=0) {
                verify(context,particular,n,a,b,c);
                const Rational obstruction=residual(context,particular,n,a,b,c);
                if(obstruction!=-rhs) throw Error(4,"The Gauss resonance obstruction failed independent verification.");
                report["outcome"]="resonant_obstruction";
                report["verification"]="exact_obstruction_verified";
                report["verified_orders"]=n;
                report["compatibility_residual"]=obstruction.str();
                report["text"]="The exact coefficient equation at the resonant order obstructs a normalized Taylor solution.";
                return report;
            }
            free[n+1]=1;
            report["compatibility_residual"]="0";
        } else {
            particular[n+1]=numerator*particular[n]/denominator;
            checkCoefficient(particular[n+1]);
            if(resonance) {
                free[n+1]=numerator*free[n]/denominator;
                checkCoefficient(free[n+1]);
            }
        }
    }
    verify(context,particular,top,a,b,c);
    if(resonance) verify(context,free,top,a,b,c);
    const int degree=finiteDegree(a,b,0,order);
    verifyTerminating(context,particular,degree,a,b,c);
    if(resonance) {
        const int freeDegree=finiteDegree(a,b,*resonance+1,order);
        verifyTerminating(context,free,freeDegree,a,b,c);
        report["free_polynomial_degree"]=freeDegree;
        report["free_starts_at"]=*resonance+1;
    }
    report["polynomial_degree"]=degree;
    report["verified_orders"]=top;
    report["outcome"]=resonance?"resonant_family":degree>=0?"terminating_polynomial":"regular_truncation";
    report["verification"]="exact_residual_verified";
    report["rows"]=order+1;
    report["columns"]=resonance?2:1;
    report["column_meanings"]=resonance?Json::array({"particular","free_direction"}):Json::array({"normalized"});
    auto entries=Json::array();
    for(std::size_t n=0;n<=order;++n) {
        entries.push_back(context.source(context.rational(particular[n].str())));
        if(resonance) entries.push_back(context.source(context.rational(free[n].str())));
    }
    report["entries"]=std::move(entries);
    report["text"]=resonance?"Verified normalized Taylor family at a compatible resonance.":
                   degree>=0?"Verified terminating Gauss polynomial.":"Verified normalized Gauss Taylor coefficients.";
    return report;
}

}
