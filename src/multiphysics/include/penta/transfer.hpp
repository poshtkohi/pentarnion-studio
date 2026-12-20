#pragma once

#include "refinement.hpp"

namespace penta::mp {

// Prolong one scalar P1 coordinate from coarse.points to fine.points.
// Use one independent call per real coordinate and per side of a jump.
// Coarse and fine must select precisely the same physical support in
// matching units. Child facets and volumes must be nested affine splits.
// Integrals are preserved parent by parent up to roundoff.
std::vector<double> transferP1(const Refinement&, const Domain& coarse,
                               const Domain& fine, std::span<const double> values,
                               const Check& check={});

} // namespace penta::mp
