#pragma once
#include "domain.hpp"

namespace penta::mp {

// Values follow Domain::points and define a continuous P1 field over the
// restricted mesh. Probing outside the support is an error.
double integrate(const Domain&, std::span<const double> values, const Check& check = {});
double average(const Domain&, std::span<const double> values, const Check& check = {});
double probe(const Domain&, std::span<const double> values, const Point&, const Check& check = {});
// Samples have one row per node, one column per frame, in row-major order.
// Locate the probe once, then reuse its P1 weights for the entire history.
std::vector<double> probeHistory(const Domain&, std::span<const double> samples, std::size_t frames,
                                 const Point&, const Check& check = {});

// Side and volume domains must come from the same SI mesh. Trace and jump
// return values at side.points. Jump is the first trace minus the second.
std::vector<double> trace(const Domain& volume, const Domain& side, std::span<const double> values,
                          const Check& check = {});
std::vector<double> jump(const Domain& a, const Domain& b, const Domain& side,
                         std::span<const double> av, std::span<const double> bv,
                         const Check& check = {});

// Flux is constant per volume element. Integrate its outward normal
// component. Every selected facet must have a unique owner in volume.
double outwardFlux(const Domain& volume, const Domain& side, std::span<const Point> flux,
                   const Check& check = {});

} // namespace penta::mp
