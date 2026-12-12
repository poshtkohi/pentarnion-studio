#pragma once

#include "symbolic_core.hpp"

#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string_view>

namespace penta::symbolic::core {
std::optional<nlohmann::json> executeFlint(ScalarContext&, const nlohmann::json&, std::string_view action);
}
