#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace penta::cad {

// Value semantics across interpreter snapshots. Never expose an OCCT object
// or a process-dependent handle in a script, session or mesh.
struct Shape {
    std::string brep;
    int dim = 0;
    double area = 0, volume = 0, length = 0;
    std::array<double, 6> bounds{};  // xmin, ymin, zmin, xmax, ymax, zmax
    int vertices = 0, edges = 0, faces = 0, solids = 0;
};

// Display-only tessellation in CAD coordinates. Indices start at zero.
// Separate face nodes preserve sharp edges for shading. Parts are positive
// solid (or sheet face) IDs, independent of mesh tags.
struct Preview {
    std::vector<std::array<double,3>> points;
    std::vector<std::array<std::size_t,3>> triangles;
    std::vector<std::array<std::size_t,2>> edges;
    std::vector<int> parts;
    static constexpr std::size_t limit=500000;
    static constexpr std::uint64_t format=0x5043414400010000ULL + sizeof(std::size_t);
};

Preview tessellate(const std::string& brep);

struct Table {
    std::size_t rows = 0, cols = 0;
    std::vector<double> values;  // row major
};

Shape construct(const std::string& op, const std::vector<double>& args = {},
                const std::vector<std::string>& inputs = {}, const Table& points = {});
Shape read_file(const std::string& path);
void write_file(const std::string& brep, const std::string& path);

} // namespace penta::cad
