#pragma once
#include "penta/scene.hpp"

namespace penta::mp::gizmo {
using Point=scene::Point;
using Pixel=std::array<double,2>;

enum class Mode { Move, Rotate, Scale };
struct Transform {
    Mode mode=Mode::Move;
    Point pivot{},delta{},axis{0,0,1};
    double angle=0,factor=1; // radians, positive uniform scale
};
Point apply(const Transform&,Point);

// Freeze the orthographic frame for the duration of one drag. screen is
// the pivot in pixels, y down. right x up points toward the observer.
// A planar frame edits geometry in XY and allows only rotation about Z.
struct Frame {
    Point pivot{};
    Pixel screen{};
    Point right{1,0,0},up{0,1,0},eye{0,0,1};
    double scale=1,length=90; // pixels per world unit, handle size in pixels
    bool planar=false;
};
Pixel project(const Frame&,Point);

enum class Handle { None, X, Y, Z, XY, YZ, ZX, Center };
struct Path {
    Handle handle;
    std::vector<Pixel> points;
};
// Draw the returned paths directly. The axes are two-point segments,
// pads are four-corner polygons, Center is one point, rings are closed.
std::vector<Path> paths(const Frame&,Mode);
// A host drawing axis labels beyond the arrowheads can include them in picking.
Handle pick(const Frame&,Mode,Pixel,double tolerance=8,double labelOffset=0);

enum class Snap { Off, Grid, Vertex, Edge, Surface };
struct Settings {
    Snap snap=Snap::Off;
    double grid=0.1,angle=0.2617993877991494,factor=0.1,tolerance=12;
};
struct Drag {
    Transform transform;
    std::optional<Point> target; // feature under cursor before constraints
};
// Supply the original press and the current position. The transform
// always acts on the original body, never on the preceding drag result.
// The grid uses world coordinates. Any active snap uses the given angle
// (radians) and scale increments. Supply only visible display bodies and
// exclude every part belonging to the selected geometry step.
Drag drag(const Frame&,Mode,Handle,Pixel start,Pixel current,
          const Settings& settings={},std::span<const scene::Body> bodies={},
          std::span<const std::size_t> excluded={});
} // namespace penta::mp::gizmo
