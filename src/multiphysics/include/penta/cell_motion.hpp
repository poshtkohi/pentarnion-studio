#pragma once
#include "penta/cell_domain.hpp"

namespace penta::mp::cell {
// Homothetic deformation driven by osmotic flow. Charge and particle
// amounts move with material volumes facing a finite mixed reservoir.
// Vector displacements use the mesh units for direct rendering.
Output motionWithKinetics(const Input&,const PatchKinetics&);
} // namespace penta::mp::cell
