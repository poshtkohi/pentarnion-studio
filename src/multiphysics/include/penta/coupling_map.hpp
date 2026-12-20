#pragma once
#include "domain.hpp"

namespace penta::mp {
// Sparse CSR transfer P on affine P1 spaces. Rows are target nodes and
// columns are source nodes in Domain order. Integrated loads transfer
// in the reverse direction by P^T. For a nodal density, multiply by its
// nodal measure before applying P^T and divide by the destination measure.
struct CouplingMap {
    std::vector<std::size_t> offsets,columns;
    std::vector<double> weights,sourceWeights,targetWeights;
    std::vector<double> apply(std::span<const double> source) const;
    std::vector<double> transpose(std::span<const double> targetLoads) const;
    // Target integral minus source integral, including planar thickness.
    double defect(std::span<const double> source,std::span<const double> target) const;
};
// Nonmatching segments, triangles and tetrahedra covering the same physical
// region or surface. Build each support with buildDomain or domainSupport.
// Integrate source and test basis products on the geometric intersections
// and divide by the lumped target mass. The map preserves constants, total
// integral and positivity. It is a weighted projection, not node sampling.
CouplingMap couplingMap(const Domain& source,const Domain& target,const Check& check={});
} // namespace penta::mp
