#pragma once

#include <cstddef>
#include <string_view>

namespace penta::symbolic::predicate {
inline constexpr auto conditionFormat = "PentarnionSymbolicCondition-v1";
inline constexpr auto piecewiseFormat = "PentarnionSymbolicPiecewise-v1";
inline constexpr std::size_t maximumBytes = 256 * 1024;
inline constexpr std::size_t maximumNodes = 128;
inline constexpr std::size_t maximumDepth = 16;
inline constexpr std::size_t maximumBranches = 16;
inline constexpr std::size_t maximumNames = 128;
inline constexpr std::size_t maximumGuards = 64;

inline bool relation(std::string_view name) {
    return name == "eq" || name == "ne" || name == "lt" ||
           name == "le" || name == "gt" || name == "ge";
}

inline bool junction(std::string_view name) { return name == "and" || name == "or"; }
inline bool scalarTest(std::string_view name) { return relation(name) || name == "defined"; }

inline bool algebraFamilyProperty(std::string_view name) {
    return name=="commutative" || name=="associative" || name=="alternative" || name=="flexible";
}

inline bool algebraProperty(std::string_view name) {
    return name=="unital" || name=="commutative" || name=="associative" || name=="alternative" ||
           name=="power_associative" || name=="conjugation" || name=="positive_metric" || name=="division";
}
}
