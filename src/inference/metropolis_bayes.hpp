#pragma once

#include "discrete_bayes.hpp"
#include <optional>

namespace penta::inference::bayes {

struct MetropolisRequest {
    std::span<const double> starts,proposalFactor,lower,upper;
    std::span<const double> proposalCovariance,proposalCenter;
    std::size_t dimension=0,chains=0,warmup=500,draws=2000,thin=1;
    std::size_t diagnosticsLag=128,predictionSize=0,predictiveNormals=0,proposalDegrees=0;
    double maximumSeconds=45;
    std::uint64_t seed=0,maximumWork=50'000'000;
    bool adapt=true,slice=false;
    std::size_t sliceStepsOut=32,sliceMaximumShrinks=1024;
    std::span<const double> hmcMass;
    std::size_t hmcLeapfrogSteps=12;
    double hmcStepSize=.1,hmcTargetAcceptance=.8;
    std::function<std::optional<double>(std::span<const double>,std::span<double>)> logDensityGradient;
    std::function<std::optional<double>(std::span<const double>)> logDensity;
    std::function<void(std::span<const double>,std::span<double>)> predict;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct MetropolisResult {
    std::vector<double> samples,logDensity,chain,mean,covariance,quantiles;
    std::vector<double> acceptance,warmupAcceptance,proposalMultiplier,proposalFactor;
    std::vector<double> rhat,bulkEss,tailEss,diagnosticsAvailable,essLagLimited;
    std::vector<double> predictiveSamples,predictiveMean,predictiveCovariance;
    std::vector<double> hmcStepSize,hmcDivergences,hmcWarmupDivergences;
    std::uint64_t gradientEvaluations=0;
    std::uint64_t evaluations=0,outsideSupport=0,work=0;
};

MetropolisResult metropolis(const MetropolisRequest& request);

} // namespace penta::inference::bayes