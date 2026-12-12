#pragma once
#include "modules/bifurcation_api.h"
#include "ode/native_ode.hpp"
#include <filesystem>
#include <vector>
namespace penta::orbits::bifurcation {
struct CurveCheckpoint {
    std::string signature,checksum;
    std::vector<double> point,tangent;
    double nextStep=0;
};
struct CurveOptions {
    CurveCheckpoint resume;
    bool requested=false;
    std::size_t parameter=0,points=21;
    double step=.05,minimumStep=.0001,maximumStep=.05;
    double minimumParameter=-1e6,maximumParameter=1e6;
};
struct Options {
    CurveOptions curve;
    std::uint32_t kind=PENTA_BIFURCATION_FOLD;std::size_t parameter=0,maximumIterations=25;
    double auxiliary=6.283185307179586,minimumParameter=-1e6,maximumParameter=1e6;
    double minimumAuxiliary=1e-4,maximumAuxiliary=1e6,tolerance=1e-7,spectralTolerance=1e-5;
    double transversalityTolerance=1e-6,fdStep=1e-4,parameterStep=1e-4,fdAgreement=1e-3,maximumSeconds=120;
    // A positive parameter displacement requests the local seed and shooting.
    double hopfSeedStep=0;
    std::size_t maximumBytes=64*1024*1024;ode::SolveOptions solver;
};
struct HopfNormalForm {
    bool computed=false;
    double coefficient=0,signTolerance=0,phaseDifference=0,eigenpairResidual=0,eigenpairCondition=0;
    double minimumSolveRcond=0;
    int orbitParameterDirection=0;
    std::string criticality="not_applicable",message,thirdDerivativeKey;
    std::string orbitStatus="not_requested",orbitMessage;
    double orbitSeedParameter=0,orbitSeedPeriod=0,orbitPeriod=0,orbitClosureResidual=0,orbitNeutralError=0;
    std::vector<double> orbitSeedState,orbitState,multipliersReal,multipliersImag;
};
struct CurveResult {
    CurveCheckpoint checkpoint;
    bool completed=false,requested=false,resumed=false;
    std::size_t rows=0,physicalDimension=0,augmentedDimension=0,evaluations=0,iterations=0;
    std::string status="not_requested",message;
    std::vector<double> state,primary,secondary,frequency,residuals,stepSizes,tangents;
    std::vector<double> modeReal,modeImag,spectrumVerified,extraCriticalModes;
};
struct Result {
    CurveResult curve;
    HopfNormalForm hopf;
    std::vector<double> state,vectorReal,vectorImag,matrix,spectrumReal,spectrumImag,history;
    penta_bifurcation_request_v1 report{};
    std::size_t steps=0,rhsEvaluations=0;bool cacheHit=false;
    std::string key,derivativeKey,fingerprint;
};
Result refine(const language::OdeDefinition&,double gamma,const std::vector<double>& initial,
    const std::vector<double>& parameters,const Options&,const ode::NativeOptions& = {},std::filesystem::path directory={});
}
