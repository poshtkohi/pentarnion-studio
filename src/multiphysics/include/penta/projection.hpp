#pragma once
#include "spaces.hpp"
namespace penta::mp {
// Extend one scalar coordinate to a nested space, preserving separate traces.
// Pass an empty Refinement for p elevation on the same mesh.
std::vector<double> transferSpace(const Refinement&,const Space& coarse,const Space& fine,
                                  std::span<const double> values,const Check& check={});
} // namespace penta::mp
