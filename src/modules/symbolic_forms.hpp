#pragma once

#include "symbolic_core.hpp"

#include <nlohmann/json_fwd.hpp>

namespace penta::symbolic::core {

// Alternating forms use increasing coordinate-index tuples in lexicographic order.
// The exterior and wedge operations require no metric or multiplication algebra.
nlohmann::json executeExteriorForm(ScalarContext&, const nlohmann::json&);

}
