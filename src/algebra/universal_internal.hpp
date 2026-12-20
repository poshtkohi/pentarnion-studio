#pragma once
#include "universal.hpp"
#include <nlohmann/json.hpp>
#include <array>

namespace penta::algebra::universal {
struct Definition::Data {
    std::string name,id,hash,sourceHash,sourceJson,builtinKind,convention,coefficientDomain;
    std::optional<QuadraticField> quadraticField;
    std::size_t dimension=0;
    std::vector<std::string> basis;
    std::vector<Term> terms;
    std::vector<double> table,unit,conjugation,metric,quadraticTrace;
    std::vector<std::string> unitExact,conjugationExact,metricExact;
    Properties properties;
    std::string canonical;
};
namespace detail {
[[nodiscard]] std::string sha256(std::string_view);
[[nodiscard]] std::shared_ptr<Definition::Data> makeBuiltin(std::string_view,const BuiltinOptions&);
[[nodiscard]] double finite(long double);
[[nodiscard]] std::size_t slot(std::size_t n,std::size_t i,std::size_t j,std::size_t k);
void finishDefinition(Definition::Data&);
// Only canonical expressions produced by the importer reach this helper.
inline std::array<std::string_view,2> quadraticParts(std::string_view expression){
    if(!expression.starts_with('('))return {expression,"0"};
    const auto separator=expression.find(")+(");
    constexpr std::string_view suffix=")*sqrt(2)";
    if(separator==expression.npos||!expression.ends_with(suffix)||separator+3>=expression.size()-suffix.size())
        throw Error("A4020","Invalid canonical quadratic coefficient.");
    return {expression.substr(1,separator-1),
            expression.substr(separator+3,expression.size()-suffix.size()-separator-3)};
}
void builtinProduct(std::string_view,std::span<const double>,std::span<const double>,std::span<double>);
}
}
