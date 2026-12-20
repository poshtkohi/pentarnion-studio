#pragma once
#include "evolution.hpp"
#include "observables.hpp"

namespace penta::mp {
// Scalar P1 blocks on independent subdomains of one conforming mesh.
// Stationary solves return final only. Transients include all requested frames.
bool needsDomains(const Component&, const SystemStudy&);
TransientSolution solveDomains(const Model&, const SystemStudy&,
    std::optional<TimeOptions> time = {}, const Check& check = {});

// Prepare a named volume or surface in SI, in result row order.
Domain domainSupport(const Component&, Entity, const std::string& selection,
                     const Check& check = {});
} // namespace penta::mp
