#pragma once

#include "scalar_elementary.hpp"

namespace penta::algebra::elementary {

inline bool supportsPentarnion(std::string_view name) {
    return name == "exp" || scalar_math::isTrigHyperbolic(name);
}

inline constexpr bool supportsComplexSliceTrig(std::string_view kind) {
    return kind == "quaternion" || kind == "octonion";
}

// Keep the original proved exponential capability for general tables.
// Other scalar elementary operations are explicitly available only on the
// applicable built-in definitions.
inline bool supportsUniversal(std::string_view kind, std::string_view name) {
    if (name == "exp") return true;
    if (kind == "real") return scalar_math::hasRealUnary(name);
    if (kind == "complex") return scalar_math::hasComplexUnary(name);
    return supportsComplexSliceTrig(kind) && scalar_math::isTrigHyperbolic(name);
}

} // namespace penta::algebra::elementary
