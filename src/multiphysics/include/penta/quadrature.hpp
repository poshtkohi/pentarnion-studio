#pragma once
#include "basis.hpp"

namespace penta::mp {
struct QuadraturePoint {
    Bary bary{};
    double weight{}; // weights sum to one on a simplex
};
// Positive interior rule, exact to at least degree (1..12) in reference coordinates.
const std::vector<QuadraturePoint>& quadrature(int dim,int degree=5);
} // namespace penta::mp
