#pragma once

#include "symbolic_core.hpp"

#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string_view>

namespace penta::symbolic::core {
// Advanced operations over an explicitly ordered list of rational indeterminates.
std::optional<nlohmann::json> executePolynomials(ScalarContext&, const nlohmann::json&, std::string_view action);
// Exact real zero test on the expression's original domain, using circle and
// principal-root relations. False also covers unsupported or unresolved inputs.
bool proveAnalyticRationalZero(ScalarContext&, const Expr&);
}
