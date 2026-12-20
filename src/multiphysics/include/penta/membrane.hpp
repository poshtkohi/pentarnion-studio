#pragma once
#include "penta/cellular.hpp"

namespace penta::mp::cell {
// One patch per node or quadrature point. Time in ms, voltage in mV,
// capacitance in uF/cm^2, conductance in mS/cm^2 and current in uA/cm^2.
// Positive ionic current leaves the cell. Positive stimulus enters it.
enum class MembraneKind { passive, hodgkin_huxley, markov, custom };

struct Transition {
    std::size_t from, to;                 // zero-based
    double rate, slope=0;                 // rate * exp(slope * (V - v0)) per ms
};

struct ChannelContext {
    double time, voltage, strain;
};
struct ChannelResponse {
    double conductance=0, reversal=0;     // outward = g * (V - E) + extra
    double extra=0, open_probability=0;
};
// A host can capture its own kinetic model and site properties. State lives
// on the patch, not in the callbacks. advance integrates one interval at
// fixed voltage and strain, starting at context.time. evaluate returns the
// unscaled current law. The host need not link Studio or a graphical toolkit.
struct ChannelKinetics {
    std::vector<double> initial;
    std::function<void(ChannelContext,double,std::span<double>)> advance;
    std::function<ChannelResponse(ChannelContext,std::span<const double>)> evaluate;
};

struct MembraneParameters {
    MembraneKind kind=MembraneKind::passive;
    double cm=1, v0=-65, g_leak=0.1, e_leak=-65, density=1;
    double g_na=120, e_na=50, g_k=36, e_k=-77;
    double g_max=1, e_rev=0;
    // Markov mode accepts arbitrary directed graphs. Supply one initial
    // probability and open weight per state. Empty vectors select C <-> O.
    std::vector<double> initial, open_weights;
    std::vector<Transition> transitions;
    ChannelKinetics custom;
};

struct MembraneState {
    double voltage=-65, m=0, h=0, n=0;
    std::vector<double> probabilities, channel;
};
struct MembraneCurrents {
    double ionic=0, leak=0, sodium=0, potassium=0, channel=0;
    double open_probability=0;
    // Interval-mean currents from stepMembrane. 'ionic' above is the
    // instantaneous end current. clamp = capacitive + mean_ionic.
    double capacitive=0, mean_ionic=0, clamp=0;
};

MembraneState initialMembrane(const MembraneParameters&);
MembraneCurrents membraneCurrents(const MembraneParameters&,const MembraneState&,
                                  double time,double strain=0);
// Optional command imposes voltage throughout this step. The required
// clamp current includes the initial jump charge divided by dt. Otherwise
// the applied current is held constant and V evolves. State changes only
// after a successful step. Call once per piecewise constant input interval.
MembraneCurrents stepMembrane(const MembraneParameters&,MembraneState&,double time,
                              double dt,double current,
                              std::optional<double> command=std::nullopt,double strain=0);
} // namespace penta::mp::cell
