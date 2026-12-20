#pragma once
#include "mechanics.hpp"

namespace penta::mp {
// Transfer integrated forces from fluid boundary facets to the coincident
// solid boundary in reference coordinates. Uses piecewise constant traction.
std::vector<Point> projectFluidLoad(const Component& fluid,std::string from,
    std::span<const Point> forces,const Component& solid,std::string to,int order=2,
    const Check& check={});
} // namespace penta::mp
