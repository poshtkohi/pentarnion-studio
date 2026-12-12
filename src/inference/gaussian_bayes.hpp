#pragma once

#include "discrete_bayes.hpp"
#include <optional>

namespace penta::inference::bayes {

struct GaussianControl {
    std::uint64_t maximumWork=100'000'000;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct GaussianObservation {
    std::span<const double> matrix, noise;
    std::size_t rows=0;
};

struct GaussianRequest {
    std::span<const double> priorMean, priorCovariance, observations;
    GaussianObservation observation, prediction;
    GaussianControl control;
};

struct GaussianResult {
    std::vector<double> mean, covariance, predictiveMean, predictiveCovariance;
    double logEvidence=0, informationGain=0, whitenedDataResidual=0;
    std::uint64_t work=0;
};

struct GaussianGroupedDesign {
    std::span<const double> sharedDesign,localDesign,noise;
    std::size_t rows=0;
};

struct GaussianExperiment {
    GaussianGroupedDesign design;
    std::span<const double> observations;
};

struct GaussianHierarchyRequest {
    std::span<const double> sharedMean,sharedCovariance,localCovariance;
    std::size_t localDimension=0;
    std::span<const GaussianExperiment> experiments;
    GaussianGroupedDesign prediction;
    GaussianControl control;
};

struct GaussianHierarchyResult {
    GaussianResult posterior;
    std::vector<double> sharedCovariance;
    std::vector<std::size_t> experimentOffsets;
};

GaussianHierarchyResult gaussianHierarchy(const GaussianHierarchyRequest& request);

struct GaussianShapleyResult {
    std::vector<double> effects, varianceContributions;
    double responseVariance=0, efficiencyResidual=0, monotonicityDefect=0;
    std::size_t subsets=0;
    std::uint64_t work=0;
};

GaussianShapleyResult gaussianShapley(std::span<const double> coefficients,
    std::span<const double> covariance,const GaussianControl& control);
GaussianShapleyResult gaussianShapleyQuadratic(std::span<const double> mean,std::span<const double> covariance,
    std::span<const double> linear,std::span<const double> quadratic,const GaussianControl& control);

struct GaussianScheduleResult {
    std::vector<std::size_t> indices;
    double information=0, runnerUpInformation=0;
    std::size_t schedulesChecked=0;
    std::uint64_t work=0;
};

GaussianScheduleResult gaussianSchedule(std::span<const double> covariance,std::size_t dimension,
    const GaussianObservation& pool,std::size_t selectedCount,const GaussianControl& control);

struct GaussianHierarchicalScoreRequest {
    std::span<const double> observations,noiseDesign,correlation,priorMean,priorScale;
    std::span<const std::size_t> groups;
    std::size_t groupCount=0,noiseColumns=0;
    std::function<void(std::size_t)> charge;
};

std::function<std::optional<double>(std::span<const double>,std::span<double>)>
gaussianHierarchicalScore(const GaussianHierarchicalScoreRequest& request);

std::vector<double> gaussianProposalFactor(std::span<const double> covariance,std::size_t dimension);
GaussianResult gaussianUpdate(const GaussianRequest& request);
DesignResult gaussianDesign(std::span<const double> covariance,std::size_t dimension,
    std::span<const GaussianObservation> designs,const GaussianControl& control);

} // namespace penta::inference::bayes