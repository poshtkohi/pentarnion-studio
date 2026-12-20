#pragma once
#include "penta/cellular.hpp"

namespace penta::mp::cell {
// Closed monovalent binary electrolyte in a connected tetrahedral volume.
// The x-min and x-max electrode planes have prescribed potentials 0 and
// voltage (V). Other faces are insulating. Both species are blocked on all
// faces. SI parameters, including bulk (mol/m^3) and fixed_charge (C/m^3).
// length_scale converts one mesh coordinate unit to metres.
Output resolved(const Input&);
} // namespace penta::mp::cell
