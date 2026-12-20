#pragma once
#include "mechanics.hpp"

namespace penta::mp {
// Time in seconds. Geometry and loads follow SolidStudy. In membrane mode
// (tension > 0), supply tension in N/m and region density in kg/m^2 on a
// planar mesh. Component 0 is transverse deflection and bodyForce[0] is Pa.
struct DynamicStudy {
    SolidStudy solid;
    double spectralRadius=1; // [0,1], 1 gives average-acceleration Newmark
    double massDamping=0, stiffnessDamping=0; // Rayleigh coefficients 1/s and s
    double relaxationTime=0, relaxationFraction=0; // linear solid, instantaneous E, fraction in [0,1)
    double tension=0;
    std::vector<Point> displacement, velocity; // initial values in displacement space
};
// Advance a copy for each interface iteration. Only accept the last converged
// result. Essential supports and materials are constant, loads may change.
struct DynamicState {
    double time=0;
    SolidSolution solid;
    std::vector<Point> velocity, acceleration;
    double kinetic=0;
    std::vector<Point> relaxed, imbalance; // internal history for continuation
};
DynamicState initialDynamics(const Component&,const DynamicStudy&,const Check& check={});
DynamicState stepDynamics(const Component&,const DynamicStudy&,const DynamicState&,double dt,const Check& check={});

// Undamped small-strain modes, sorted by frequency (Hz) and mass-normalised.
struct VibrationMode {
    double frequency=0, residual=0;
    std::vector<Point> displacement;
};
std::vector<VibrationMode> modalDynamics(const Component&,const DynamicStudy&,std::size_t count,const Check& check={});

// Real load amplitudes, complex displacement with exp(+i*2*pi*f*t).
struct HarmonicResponse {
    double frequency=0, residual=0;
    std::vector<Point> real, imaginary;
};
HarmonicResponse harmonicDynamics(const Component&,const DynamicStudy&,double hz,const Check& check={});
} // namespace penta::mp
