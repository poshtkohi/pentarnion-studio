#pragma once

#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string_view>

namespace penta::symbolic::core {

class ScalarContext;

std::optional<nlohmann::json> executeAlgebraicField(ScalarContext&, const nlohmann::json&, std::string_view action);

}
