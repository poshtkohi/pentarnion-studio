#pragma once

#include "cad_shapes.hpp"

#include <filesystem>
#include <functional>

namespace penta::cad {

struct Mesh {
    // One-based connectivity and geometric entity tags, ready for FEM.
    // Boundary and interface rows end with the curve or surface tag.
    Table vertices, cells, boundary, regions, quality, interfaces;
    double measure = 0;
    Table midpoints{}; // second order geometric nodes [a,b,x,y(,z)], one-based sorted edge IDs
};

// Read the toolbox's first- or second-order, all-entities ASCII MSH 2.2 output.
// 2 = XY triangles, 3 = tetrahedra, 4 = surface triangles in 3D.
Mesh read_mesh(const std::filesystem::path& path, int dim,
               const std::function<void()>& check = {});

} // namespace penta::cad
