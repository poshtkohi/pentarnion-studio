#pragma once
#include "advanced.hpp"

namespace penta::mp {
// Level one is the supplied mesh. Each transient level solves the complete
// original interval, including its events, with a fresh time integrator.
struct SpatialOptions {
    bool adaptive=false;
    std::size_t levels=3, minLevels=2, coordinate=0; // zero-based native coordinate
    double rtol=1e-3, atol=0, fieldRtol=1e-3, fieldAtol=0, markFraction=0.5;
    std::string field, quantity="maximum", indicator="combined", boundary;
    std::vector<std::string> indicatorFields; // empty selects every study field
    std::size_t maxWork=1000000; // cumulative solved real DOFs
};
struct SpatialLevel {
    std::size_t cells=0,dofs=0,marked=0;
    double quantity=0,absolute=0,relative=0,fieldChange=0,rate=0;
    bool rateValid=false;
    // RMS interlevel changes, absolute and relative, in study field order.
    std::vector<double> rms,relativeRms;
};
struct SpatialResult {
    Component component; // final mesh and selections, in original geometry units
    StudyResult solved;
    std::vector<SpatialLevel> history;
    std::string status,field,quantity;
    bool converged=false;
    // Selected coordinate on its support, in solution element order.
    std::vector<double> indicators,residual,jump,recovery;
    // Aggregate, dimensionless cell marking weights in full mesh order.
    std::vector<double> scores;
};
SpatialResult solveConvergence(const Model&,const SystemStudy&,const StudyPlan&,
                               const SpatialOptions& options={},const Check& check={});
} // namespace penta::mp
