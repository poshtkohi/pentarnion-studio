#pragma once
#include "mp.hpp"
#include <span>

namespace penta::mp {

inline constexpr std::size_t noDomainIndex = std::size_t(-1);

struct DomainElement {
    Cell cell;                      // local point indices in input corner order
    std::size_t parent{};           // source row at this entity location
    std::array<std::size_t,2> owners{noDomainIndex,noDomainIndex}; // original cell IDs
    std::array<Point,4> gradients{}; // tangential for boundary and interface facets
    double measure{};               // includes thickness for planar meshes
};

struct Domain {
    Entity location = Entity::Region;
    int dimension{};                // ambient dimension (2 or 3)
    int corners{};                  // dimension+1 for volume, dimension for surface
    std::vector<Point> points;
    std::vector<std::size_t> vertices, local; // local -> original and inverse
    std::vector<DomainElement> elements;
    std::vector<std::size_t> elementOf; // source row -> local element
    std::vector<double> weights;     // lumped P1 nodal measures
    double measure{};
    double thickness = 1;
};

// SI geometry. Rows index mesh.cells, mesh.boundary or mesh.interfaces in
// the requested order. An empty span selects all rows at that location.
// Unselected inverse entries are noDomainIndex. Interior facet owners are
// ordered by input cell ID, independent of winding and material names.
Domain buildDomain(const Mesh& mesh, Entity location, std::span<const std::size_t> rows = {},
                   double thickness = 1, const Check& check = {});

} // namespace penta::mp
