#pragma once
#include "penta/cell_domain.hpp"

namespace penta::mp::cell {
// Bind a separate state vector at each membrane face. This factory is called
// only during initialisation. The host controls the lifetime of captures.
// Coordinates are in metres. The cell solver evaluates the ionic driving force
// and consumes open_probability, not a second current from the same channel.
Output simulate(const Input&,const PatchKinetics& kinetics);
} // namespace penta::mp::cell
