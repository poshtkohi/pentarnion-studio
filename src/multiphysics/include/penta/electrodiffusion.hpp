#pragma once
#include "penta/cellular.hpp"

namespace penta::mp::cell {
// SI units throughout. A positive flux travels from the first node to the last.
// The channel is sampled at n+1 equally spaced nodes including both endpoints.
struct Electrolyte {
    double length=8e-8, temperature=298.15, permittivity=6.95e-10;
    int zPlus=1, zMinus=-1;
    double dPlus=2e-9, dMinus=1e-9;
};
struct IonProfile {
    std::vector<double> positive,negative,potential; // mol/m^3, mol/m^3, V
};
struct Transport {
    IonProfile profile;
    std::vector<double> fluxPlus,fluxMinus; // mol/(m^2 s), one per interior face
    double leftCharge=0,rightCharge=0;      // electrode charges, C/m^2
    double residual=0,balance=0;            // scaled equation and conservation errors
    unsigned iterations=0;
};

// dt=0 solves a steady open channel with reservoir concentrations at the ends.
// dt>0 advances by backward Euler with two blocking walls (zero ionic flux).
// Both cases prescribe the two endpoint potentials in state. The interior
// potential is a Newton initial guess. The optional fixed volume charge density
// has one value (C/m^3) per node and excludes the mobile ions.
Transport solveIons(const Electrolyte&,const IonProfile& state,double dt,
                    std::span<const double> fixedCharge={},const scene::Check& check={});

// Studio-independent adapters. All fields are projections of a one-dimensional
// profile onto normalized x (or y for a slit). The display mesh is not a PDE grid.
Output ions(const Input&);
} // namespace penta::mp::cell
