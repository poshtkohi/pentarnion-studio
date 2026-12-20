#pragma once
#include "penta/membrane.hpp"

namespace penta::mp::cell {
// Tetrahedra store concentration and potential. Shared faces carry fluxes.
// Coordinates are multiplied by length_scale (default 1e-6 m).
// Positive area/centroid-distance links define a conservative graph model.
// On skew tetrahedra this is not a linearly exact flux reconstruction.
// Relaxation on each link is exact, but network mixing requires step
// refinement relative to diffusion times. In active studies the current
// solve uses lagged concentrations, followed by salt diffusion (first-order
// splitting). Check mesh and time refinement before interpreting results.
// Nodal values are for display. They average jumps at material interfaces.
// Use the membrane_voltage and compartment traces for one-sided contrasts.
// A host may supply a kinetic gate at each reference face centroid (m).
// advance and evaluate use ChannelContext (ms, mV, strain) from membrane.hpp.
// Only open_probability is consumed. The study supplies the channel density
// and changing Nernst voltage. Each patch has independent state.
using PatchKinetics=std::function<ChannelKinetics(const scene::Point&)>;
Output domainWithKinetics(const Input&,const PatchKinetics&);

namespace cell_detail {
struct WaterStep {double ratio,speed;}; // volume ratio, speed m/s
using WaterLaw=std::function<WaterStep(double,double,double,double,double,double)>;
// Current volume ratio, reference volume/area, internal and external
// concentrations, and dt are in SI. Empty water law means fixed geometry.
Output evolve(const Input&,const PatchKinetics&,const WaterLaw&);
}
} // namespace penta::mp::cell
