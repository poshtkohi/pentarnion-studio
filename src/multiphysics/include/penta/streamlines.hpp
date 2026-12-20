#pragma once
#include "deformation.hpp"
namespace penta::mp {
struct FlowSample {
    double time;
    std::span<const Point> velocity;
};
struct TraceOptions {
    double step=0; // metres along a streamline or seconds along a pathline
    std::size_t maxSteps=200;
    bool backward=false;
};
struct FlowPaths {
    std::vector<Point> points;
    std::vector<double> speed, time;
    std::vector<std::size_t> offsets; // includes end sentinel
};
// One frame traces streamlines. Consecutive frames give particle pathlines.
FlowPaths traceFlow(const Space&,std::span<const FlowSample>,std::span<const Point> seeds,
                    TraceOptions options={},const Check& check={});
// Zero radius draws polylines. Positive radius gives triangulated 3D tubes.
FieldView flowGeometry(const FlowPaths&,double radius=0,const Check& check={});
} // namespace penta::mp
