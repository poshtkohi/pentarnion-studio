#pragma once

#include "ode/native_ode.hpp"
#include <string>
#include <vector>

namespace penta::orbits {

struct BoundaryValueOptions {
    std::vector<double> knots, left, right, nodeConstraints, target, nodeGuess;
    std::size_t maxIterations=20, samplesPerInterval=8;
    double tolerance=1e-7, maximumSeconds=45;
    bool collocation=false;
    std::size_t maxKnots=0, maxRefinements=6, maxRhsEvaluations=50000;
    double defectTolerance=1e-5;
    ode::SolveOptions solver;
};

struct BoundaryValueResult {
    std::vector<double> nodes, times, states, history, knots, meshHistory, intervalDefects;
    double collocationResidual=0, defectResidual=0;
    std::size_t refinements=0, rhsEvaluations=0;
    bool defectChecked=false;
    double boundaryResidual=0, continuityResidual=0, shootingResidual=0, rcond=0;
    std::size_t iterations=0, flowEvaluations=0, steps=0;
    bool converged=false, verified=false, cacheHit=false;
    std::string status, cacheKey;
};

BoundaryValueResult solveBoundaryCollocation(const ode::PreparedModel& model,double gamma,
    const std::vector<double>& initial,const std::vector<double>& parameters,
    const BoundaryValueOptions& options,const ode::NativeOptions& native);

BoundaryValueResult solveBoundaryValue(const language::OdeDefinition& definition,double gamma,
    const std::vector<double>& initial,const std::vector<double>& parameters,
    const BoundaryValueOptions& options,const ode::NativeOptions& native);

} // namespace penta::orbits