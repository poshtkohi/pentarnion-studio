#include "science/cad_shapes.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace {
using namespace penta::cad;
using std::numbers::pi;
int checks = 0;

void expect(bool condition, const std::string& label)
{
    ++checks;
    if (!condition) throw std::runtime_error(label);
}

void near(double actual, double expected, const std::string& label, double tol = 1e-7)
{
    expect(std::abs(actual - expected) <= tol * std::max(1.0, std::abs(expected)),
           label + " expected " + std::to_string(expected) + ", got " + std::to_string(actual));
}

template<class F>
void rejects(F work, const std::string& label)
{
    try {
        work();
    } catch (const std::runtime_error&) {
        ++checks;
        return;
    }
    throw std::runtime_error("Invalid case accepted: " + label);
}

void planar()
{
    const auto plate = construct("cadrectangle", {-2, -2, 4, 4});
    expect(plate.dim == 2 && !plate.solids && plate.faces == 1 && plate.edges == 4 &&
           plate.vertices == 4, "rectangle topology");
    near(plate.area, 16, "rectangle area");
    near(plate.length, 16, "rectangle perimeter");
    near(plate.volume, 0, "rectangle volume");
    const auto disk = construct("caddisk", {0, 0, 1});
    near(disk.area, pi, "disk area");
    near(disk.length, 2*pi, "disk perimeter");
    const auto otherDisk = construct("caddisk", {1, 0, 1});
    const auto lens = construct("cadintersect", {}, {disk.brep, otherDisk.brep});
    near(lens.area, 2*pi/3 - std::sqrt(3.0)/2, "two circular segments");
    const auto ellipse = construct("cadellipse", {2, 3, 1, 2});
    near(ellipse.area, 2*pi, "ellipse area");
    near(ellipse.bounds[0], 1, "ellipse xmin");
    near(ellipse.bounds[4], 5, "ellipse ymax");
    const auto polygon = construct("cadpolygon", {}, {}, {5, 2, {0,0, 2,0, 1,1, 0,2, 0,0}});
    near(polygon.area, 2, "closed polygon");
    near(construct("cadpolygon", {}, {}, {3, 2, {0,0, 0,1, 1,0}}).area, .5,
         "clockwise implicitly closed triangle");
    const auto hole = construct("caddifference", {}, {plate.brep, disk.brep});
    near(hole.area, 16-pi, "perforated plate");
    near(hole.length, 16+2*pi, "hole perimeter");
    near(construct("cadextrude", {0, 0, 3}, {hole.brep}).volume, 3*(16-pi), "bored extrusion");
    const auto other = construct("cadrectangle", {0, -2, 4, 4});
    near(construct("cadintersect", {}, {plate.brep, other.brep}).area, 8, "intersection");
    const auto fused = construct("cadunion", {}, {plate.brep, other.brep});
    near(fused.area, 24, "union");
    expect(fused.faces == 1 && fused.edges == 4, "planar union removes partition boundaries");
    const auto split = construct("cadfragment", {}, {plate.brep, other.brep});
    expect(split.faces == 3, "partition into three faces");
    near(split.area, 24, "partition area");
    near(split.length, 28, "partition perimeter and unique interfaces");
}

void solids()
{
    const auto box = construct("cadbox", {0, 0, 0, 2, 3, 4});
    expect(box.dim == 3 && box.solids == 1 && box.faces == 6 && box.edges == 12 &&
           box.vertices == 8, "box topology");
    near(box.area, 52, "box area");
    near(box.volume, 24, "box volume");
    near(box.length, 36, "box edge length");
    const auto sphere = construct("cadsphere", {0, 0, 0, 2});
    near(sphere.volume, 32*pi/3, "sphere volume");
    near(sphere.area, 16*pi, "sphere area");
    // The cutting circle crosses a seam of the periodic spherical surface.
    const auto otherSphere = construct("cadsphere", {2, 0, 0, 2});
    const auto overlap = construct("cadintersect", {}, {sphere.brep, otherSphere.brep});
    near(overlap.volume, 10*pi/3, "two spherical caps");
    near(overlap.area, 8*pi, "spherical lens area");
    const auto bore = construct("cadcylinder", {1, 1.5, -.25, .5, 4.5});
    const auto drilled = construct("caddifference", {}, {box.brep, bore.brep});
    near(drilled.volume, 24-pi, "through-hole volume");
    near(drilled.area, 52+3.5*pi, "through-hole area");
    near(construct("cadcylinder", {1, 2, 3, 2, 3}).volume, 12*pi, "cylinder volume");
    near(construct("cadcone", {0, 0, 0, 2, 0, 3}).volume, 4*pi, "cone volume");
    near(construct("cadcone", {0, 0, 0, 1, 2, 3}).volume, 7*pi, "frustum volume");
    near(construct("cadtorus", {0, 0, 0, 3, 1}).volume, 6*pi*pi, "torus volume");
    const auto moved = construct("cadtranslate", {1, 0, 0}, {box.brep});
    near(moved.bounds[0], 1, "translation xmin");
    near(moved.bounds[3], 3, "translation xmax");
    const auto turn = construct("cadrotate", {0, 0, 0, 0, 0, 1, pi/2}, {box.brep});
    near(turn.bounds[0], -3, "rotation xmin");
    near(turn.bounds[4], 2, "rotation ymax");
    const auto reflected = construct("cadmirror", {0, 0, 0, 0, 0, 1}, {box.brep});
    near(reflected.bounds[2], -4, "reflection zmin");
    near(reflected.volume, 24, "reflection orientation");
    near(construct("cadscale", {.5}, {box.brep}).volume, 3, "scaling volume");
    const auto fused = construct("cadunion", {}, {box.brep, moved.brep});
    near(fused.volume, 36, "solid union");
    expect(fused.solids == 1 && fused.faces == 6, "solid union merges coplanar faces");
    near(construct("cadintersect", {}, {box.brep, moved.brep}).volume, 12, "solid intersection");
    near(construct("caddifference", {}, {box.brep, moved.brep}).volume, 12, "solid cut");
    const auto split = construct("cadfragment", {}, {box.brep, moved.brep});
    expect(split.solids == 3 && split.faces == 16, "three solid partitions with shared interfaces");
    near(split.volume, 36, "solid partition");
    near(split.area, 90, "partition counts each internal interface once");
    for (const auto op : {"cadfillet", "cadchamfer"}) {
        const auto cut = construct(op, {.2}, {box.brep});
        expect(cut.faces > 6 && cut.volume < 24 && cut.volume > 20, op);
    }
}

void profiles()
{
    const auto circle = construct("caddisk", {0, 0, 1});
    const auto small = construct("caddisk", {0, 0, .5});
    const auto top = construct("cadtranslate", {0, 0, 3}, {small.brep});
    near(construct("cadloft", {}, {circle.brep, top.brep}).volume, 1.75*pi, "loft volume");
    const auto sweep = construct("cadsweep", {}, {small.brep}, {2, 3, {0,0,0, 0,0,3}});
    near(sweep.volume, .75*pi, "straight pipe");
    const auto bend = construct("cadsweep", {}, {small.brep}, {3, 3, {0,0,0, 0,0,3, 2,0,3}});
    near(bend.volume, 1.25*pi, "mitred pipe");
    const auto section = construct("cadrectangle", {1, 0, 1, 2});
    near(construct("cadrevolve", {0,0,0, 0,1,0, pi}, {section.brep}).volume, 3*pi, "half turn");
    near(construct("cadrevolve", {0,0,0, 0,1,0, -2*pi}, {section.brep}).volume, 6*pi, "full turn");

    // Build the six sheet faces explicitly, as in a face-only IGES import.
    const auto base = construct("cadrectangle", {0, 0, 1, 1});
    const auto front = construct("cadrotate", {0,0,0, 1,0,0, pi/2}, {base.brep});
    const auto left = construct("cadrotate", {0,0,0, 0,1,0, -pi/2}, {base.brep});
    auto sheets = base;
    for (const auto& side : {front, left, construct("cadtranslate", {0,0,1}, {base.brep}),
                            construct("cadtranslate", {0,1,0}, {front.brep}),
                            construct("cadtranslate", {1,0,0}, {left.brep})})
        sheets = construct("cadfragment", {}, {sheets.brep, side.brep});
    expect(sheets.dim == 2 && sheets.faces == 6, "sheet collection");
    near(construct("cadsew", {1e-6}, {sheets.brep}).volume, 1, "closed shell sewing");
}

void previews()
{
    const auto plate = construct("cadrectangle", {-2,-2,4,4});
    const auto disk = construct("caddisk", {0,0,1});
    const auto perforated = tessellate(construct("caddifference", {}, {plate.brep,disk.brep}).brep);
    double area = 0, perimeter = 0;
    for (const auto& side : perforated.edges) {
        const auto& a = perforated.points.at(side[0]);
        const auto& b = perforated.points.at(side[1]);
        perimeter += std::hypot(a[0]-b[0],a[1]-b[1]);
    }
    for (const auto& tri : perforated.triangles) {
        const auto& a = perforated.points.at(tri[0]);
        const auto& b = perforated.points.at(tri[1]);
        const auto& c = perforated.points.at(tri[2]);
        const auto x = (a[0]+b[0]+c[0])/3, y = (a[1]+b[1]+c[1])/3;
        expect(std::hypot(x,y) > .99, "preview must preserve hole");
        area += std::abs((b[0]-a[0])*(c[1]-a[1]) - (c[0]-a[0])*(b[1]-a[1]))/2;
    }
    near(area,16-pi,"trimmed face area",.001);
    near(perimeter,16+2*pi,"only trimmed boundary edges",.001);

    const auto box = construct("cadbox", {0,0,0,2,3,4});
    const auto moved = construct("cadtranslate", {10,11,12}, {box.brep});
    const auto solid = tessellate(moved.brep);
    double volume = 0;
    for (const auto& tri : solid.triangles) {
        const auto& a = solid.points.at(tri[0]);
        const auto& b = solid.points.at(tri[1]);
        const auto& c = solid.points.at(tri[2]);
        expect(a[0]>=10 && a[1]>=11 && a[2]>=12, "transformed face location");
        volume += (a[0]*(b[1]*c[2]-b[2]*c[1]) + a[1]*(b[2]*c[0]-b[0]*c[2])
                 + a[2]*(b[0]*c[1]-b[1]*c[0]))/6;
    }
    near(volume,24,"oriented volume of CAD preview");
    expect(solid.edges.size()==12,"box edges exclude face diagonals and duplicates");

    const auto parts = [](const Preview& p, int count) {
        expect(p.parts.size()==p.triangles.size(),"one part per preview triangle");
        for (int i=1; i<=count; ++i)
            expect(std::find(p.parts.begin(),p.parts.end(),i)!=p.parts.end(),"missing part");
        expect(*std::max_element(p.parts.begin(),p.parts.end())==count,"too many parts");
    };
    parts(perforated,1);
    parts(tessellate(construct("cadfragment", {}, {plate.brep,disk.brep}).brep),2);
    const auto other = construct("cadtranslate", {1,0,0}, {box.brep});
    parts(tessellate(construct("cadfragment", {}, {box.brep,other.brep}).brep),3);
    for (double r : {1e-4, 1000.0}) {
        const auto curved = tessellate(construct("cadsphere", {0,0,0,r}).brep);
        expect(curved.edges.empty(), "sphere seams and poles are hidden");
        expect(curved.triangles.size()>100,"small and large spheres are resolved");
        for (const auto& p : curved.points)
            near(std::hypot(p[0],p[1],p[2])/r,1,"sphere preview radius");
    }
    rejects([]{ tessellate("not a BREP"); }, "malformed preview");
}

void io()
{
    const auto model = construct("cadbox", {0, 0, 0, 2, 3, 4});
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto file = std::filesystem::temp_directory_path() /
                      ("studio cad " + std::to_string(stamp) + ".brep");
    const auto utf8 = file.u8string();
    const std::string path(utf8.begin(), utf8.end());
    write_file(model.brep, path);
    const auto loaded = read_file(path);
    std::filesystem::remove(file);
    near(loaded.volume, 24, "BREP round trip");
    expect(loaded.faces == model.faces && loaded.vertices == model.vertices, "BREP topology");
    rejects([&] { read_file(path); }, "absent file");
}

void invalid()
{
    const auto disk = construct("caddisk", {0, 0, 1});
    const auto sphere = construct("cadsphere", {0, 0, 0, 1});
    rejects([] { construct("cadbox", {0, 0, 0, 1, -1, 1}); }, "negative length");
    rejects([] { construct("cadcone", {0, 0, 0, 1, 1, 1}); }, "ambiguous cone");
    rejects([] { construct("cadtorus", {0, 0, 0, 1, 2}); }, "spindle torus");
    rejects([] { construct("caddisk", {0, 0, std::numeric_limits<double>::infinity()}); }, "infinite radius");
    rejects([] { construct("cadpolygon", {}, {}, {4,2,{0,0, 1,1, 0,1, 1,0}}); }, "bow tie");
    rejects([] { construct("cadpolygon", {}, {}, {3,2,{0,0, 0,0, 1,0}}); }, "duplicate points");
    rejects([] { construct("cadtranslate", {1, 2, 3}, {"bad geometry"}); }, "bad BREP");
    rejects([&] { construct("cadextrude", {0, 0, 0}, {disk.brep}); }, "zero extrusion");
    rejects([&] { construct("cadextrude", {0, 0, 1}, {sphere.brep}); }, "extrude solid");
    rejects([&] { construct("cadrotate", {0,0,0, 0,0,0, 1}, {disk.brep}); }, "zero axis");
    rejects([&] { construct("cadsew", {1e-6}, {disk.brep}); }, "open shell");
    rejects([&] { construct("cadsweep", {}, {disk.brep}, {2, 3, {0,0,1, 0,0,2}}); },
            "sweep does not start on profile plane");
    rejects([&] { construct("cadfillet", {.1}, {sphere.brep}); }, "no sharp edges");
    rejects([&] { construct("cadunion", {}, {sphere.brep, disk.brep}); }, "mixed dimensions");
    rejects([&] { construct("caddifference", {}, {disk.brep, disk.brep}); }, "empty CAD result");
}
} // namespace

int main()
{
    try {
        planar();
        solids();
        profiles();
        previews();
        io();
        invalid();
        std::cout << "OpenCASCADE geometry checks passed: " << checks << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Geometry check failed after " << checks << " checks: " << error.what() << '\n';
        return 1;
    }
}
