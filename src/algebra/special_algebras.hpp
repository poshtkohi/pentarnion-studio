#pragma once

#include "pentarnion.hpp"
#include "universal.hpp"

#include <span>
#include <string_view>

namespace penta::algebra {

// The real parameters are fixed in every one-element functional calculus.
[[nodiscard]] Pentarnion specialFunction(std::string_view name,
    const Pentarnion& argument, std::span<const double> parameters = {});

namespace universal {
[[nodiscard]] Element specialFunction(std::string_view name,
    const Element& argument, std::span<const double> parameters = {});
}
}
