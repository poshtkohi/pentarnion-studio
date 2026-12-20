#pragma once

#include "domain.hpp"

namespace penta::mp {

// One nonnegative value per Domain::elements row of a single real coordinate.
// These are marking indicators, not certified bounds. |K| and |F| include
// the thickness of a planar model. h denotes diameter (mean adjacent length
// at a point of a one-dimensional support).
struct SpatialIndicators {
    // h_K sqrt(|K|) |cellSource_K|. For piecewise constant flux its interior
    // divergence vanishes. Transient storage and boundary loads are excluded.
    std::vector<double> residual;
    // Each interior face contributes h_F |F| jump(normal flux)^2 / 2
    // to the squared indicator of each neighbour. Surface supports use the
    // outward co-normal in each tangent space. Restricted edges are exterior.
    std::vector<double> jump;
    // L2(K) norm of the difference between the P1 gradient and its recovered
    // nodal interpolation. Patch averages are weighted by element measure and
    // separated by tag. Scale separately from the two flux-based quantities.
    std::vector<double> recovery;
};

// Supply the final solution in local domain order, including flux and
// cellSource. Values in SI. The domain must have been built by buildDomain.
SpatialIndicators estimateSpatial(const Domain&,const Solution&,const Check& check={});

} // namespace penta::mp
