#pragma once

#include "symbolic_core.hpp"

#include <nlohmann/json_fwd.hpp>

namespace penta::symbolic::core {

// Requests operate on checked zero-based sparse algebra tables. The runtime
// owns algebra identities and supplies the immutable rational coefficients.
nlohmann::json executeAlgebraStructure(ScalarContext&, const nlohmann::json&);
nlohmann::json executeMultilinearWords(ScalarContext&, const nlohmann::json&);
nlohmann::json executeDirectional(ScalarContext&, const nlohmann::json&);
nlohmann::json executeEulerLagrange(ScalarContext&, const nlohmann::json&);

}
