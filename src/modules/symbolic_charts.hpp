#ifndef PENTA_SYMBOLIC_CHARTS_HPP
#define PENTA_SYMBOLIC_CHARTS_HPP

#include "symbolic_core.hpp"
#include <nlohmann/json_fwd.hpp>
#include <optional>

namespace penta::symbolic::core {
// A transport dispatcher for scalar-coordinate models. The runtime owns the
// checked source and algebra contexts. This module operates on their ordered
// coefficient coordinates, so a chart never changes an algebra definition.
std::optional<nlohmann::json> executeCharts(ScalarContext&, const nlohmann::json&);
}

#endif
