#pragma once

#include "domain.hpp"

namespace penta::mp {

// Nested affine P1 refinement. Coordinates retain the input mesh units.
// Child rows are grouped by parent and retain the parent's orientation
// and tag. Vertices come from old vertices {i,i} or edge midpoints {i,j}.
// Old vertex IDs are stable. All indices are zero based.
struct Refinement {
    Mesh mesh;
    std::vector<std::size_t> cellParents, boundaryParents, interfaceParents;
    std::vector<std::array<std::size_t,2>> parents;
};

// Mark volume cells. An empty span requests one uniform level.
// Every marked triangle or tetrahedron splits into four or eight children.
// Neighbours split as needed to match the shared edges and faces.
// maxDofs limits mesh vertices here. Check the total field DOFs separately.
// Budget exhaustion throws std::length_error without modifying the input.
Refinement refineMesh(const Mesh&, std::span<const std::size_t> marked={},
                      const Limits& limits={}, const Check& check={});

} // namespace penta::mp
