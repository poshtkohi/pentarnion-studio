#pragma once
#include "deformation.hpp"
#include "solid_linearization.hpp"

namespace penta::mp {
// Compose dR_solid/d(free strain) with the driver shape functions. Use as
// the expansion callback of linearizeSolid. Row numbers use its reduced
// displacement/pressure order. Column numbers index the driver nodes.
// Accumulate repeated entries. Keep the field alive until assembly returns.
EmitExpansionEntry expansionBlock(const ExpansionField& field,EmitSolidEntry emit);
EmitExpansionEntry expansionBlock(ExpansionField&&,EmitSolidEntry)=delete;
} // namespace penta::mp
