#pragma once
#include "mp.hpp"
#include <span>
namespace penta::mp {
// One exterior boundary simplex, in the original facet node order.
// nodes index SurfaceMesh::points. corners index the parent volume cell.
struct SurfaceElement {
    Facet facet; // connectivity in the surface mesh
    std::size_t owner=0;
    std::array<std::size_t,3> corners{};
    double measure=0; // includes thickness on planar meshes
    Tensor stiffness{}; // local integrated unit tangential stiffness, stride 3
    std::array<Point,3> gradients{}; // tangential basis gradients
};
struct SurfaceMesh {
    std::vector<Point> points;
    std::vector<std::size_t> vertices; // original mesh vertex IDs
    std::vector<SurfaceElement> elements;
    std::vector<double> weights; // lumped nodal measures
    double measure=0;
};
// Supply indices into Mesh::boundary. The selection must be nonempty.
SurfaceMesh buildSurface(const Mesh&, std::span<const std::size_t> facets,
                         double thickness=1, const Check& check={});
} // namespace penta::mp
