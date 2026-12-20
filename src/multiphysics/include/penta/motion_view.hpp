#pragma once
#include "streamlines.hpp"
#include "mechanics.hpp"

namespace penta::mp {
// Physical coordinates in metres. All frames in a trajectory must use
// the same material connectivity, with values in Space::points order.
struct MovingSample {
    double time{};
    Space space;
    std::vector<Point> velocity;
};
FlowPaths traceMoving(std::span<const MovingSample>,std::span<const Point> seeds,
                      TraceOptions options={},const Check& check={});
// Superimpose the deformed structural mesh as lines without assigning a
// pressure or a velocity to the solid. Scale 1 gives the physical position.
void overlaySolid(FieldView&,const SolidSolution&,double scale=1,const Check& check={});
} // namespace penta::mp
