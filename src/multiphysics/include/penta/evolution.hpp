#pragma once
#include "equations.hpp"
#include "transient.hpp"
namespace penta::mp {
// Compile a snapshot owning its geometry, temporal laws and initial nodal data.
// List region fields before boundary fields in a shared SystemStudy.
TransientProblem compileTransient(const Model&,const SystemStudy&,const TimeOptions&,const Check& check={});
} // namespace penta::mp
