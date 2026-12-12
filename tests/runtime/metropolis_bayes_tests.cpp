#include "inference/gaussian_bayes.hpp"
#include "inference/metropolis_bayes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>

namespace {
using namespace penta::inference::bayes;

void check(bool passed,const char* message) {
    if(!passed)throw std::runtime_error(message);
}

double quadratureVariance() {
    long double mass=0,moment=0;
    constexpr int steps=4000;
    for(int i=0;i<=steps;++i) {
        const long double x=10.L*i/steps-5;
        const auto w=(i==0||i==steps)?1:i%2?4:2;
        const auto scale=w*std::exp(-.5L*x*x-.125L*x*x*x*x);
        mass+=scale;
        moment+=scale*x*x;
    }
    return static_cast<double>(moment/mass);
}

void posteriorAndPredictive() {
    const std::array<double,4> starts{-2,-.5,.5,2};
    const std::array<double,1> factor{.9},lower{-5},upper{5};
    MetropolisRequest request;
    request.starts=starts;request.proposalFactor=factor;request.lower=lower;request.upper=upper;
    request.chains=4;request.dimension=1;request.draws=3000;request.warmup=450;request.seed=914;
    request.logDensity=[](auto point){const auto x=point[0];return -.5*x*x-.125*x*x*x*x;};
    std::uint64_t charged=0;
    request.charge=[&](std::size_t work){charged+=work;};
    const auto plain=metropolis(request);
    check(plain.work==charged&&plain.evaluations>plain.samples.size()/2,"Sampler did not account for evaluation work");
    const auto expected=quadratureVariance();
    check(std::abs(plain.mean.at(0))<.08&&std::abs(plain.covariance.at(0)-expected)<.065,
          "Nonconjugate posterior disagrees with independent quadrature");
    check(plain.rhat.at(0)<1.06&&plain.diagnosticsAvailable.at(0)==1&&
          plain.bulkEss.at(0)>100&&plain.tailEss.at(0)>100,"A well-mixed benchmark did not produce usable split diagnostics");
    check(plain.chain.at(0)==1&&plain.chain.at(3000)==2&&plain.chain.back()==4,
          "Retained rows no longer preserve chain identities");

    request.predictiveNormals=1;request.predictionSize=1;
    request.predict=[](auto inputs,auto output){output[0]=inputs[0]*inputs[0]+.5*inputs[1];};
    const auto posterior=metropolis(request),repeat=metropolis(request);
    check(posterior.samples==plain.samples&&posterior.logDensity==plain.logDensity,
          "Predictive noise changed the independent proposal streams");
    check(posterior.samples==repeat.samples&&posterior.predictiveSamples==repeat.predictiveSamples,
          "Fixed seeds did not replay posterior and predictive draws");
    const auto predictionVariance=2*(1-expected)-expected*expected+.25;
    check(std::abs(posterior.predictiveMean.at(0)-expected)<.075&&
          std::abs(posterior.predictiveCovariance.at(0)-predictionVariance)<.18,
          "Predictive summaries disagree with the checked posterior moments");
}

void correlatedCoordinates() {
    const std::array<double,6> starts{-1,-1,0,0,1,1};
    const std::array<double,4> factor{.8,0,.35,.5};
    MetropolisRequest request;
    request.starts=starts;request.proposalFactor=factor;
    request.dimension=2;request.chains=3;request.draws=3000;request.warmup=350;request.seed=1081;
    request.logDensity=[](auto point) {
        const auto x=point[0],dy=point[1]-.7*x;
        return -.5*x*x-.125*x*x*x*x-dy*dy/.4;
    };
    const auto posterior=metropolis(request);
    const auto v=quadratureVariance();
    check(posterior.samples.size()==18'000&&posterior.covariance.size()==4,
          "A multidimensional posterior lost its shape");
    check(std::abs(posterior.mean[0])<.09&&std::abs(posterior.mean[1])<.09&&
          std::abs(posterior.covariance[0]-v)<.09&&
          std::abs(posterior.covariance[1]-.7*v)<.08&&
          std::abs(posterior.covariance[3]-(.49*v+.2))<.085,
          "Multivariate Metropolis disagrees with independently derived cross moments");
}

void gaussianProposalCovariance() {
    const std::array<double,6> starts{-1,-1,0,0,1,1};
    const std::array<double,4> covariance{1,.5,.5,.5},expectedFactor{1,0,.5,.5};
    const std::array<double,2> center{.2,-.1};
    MetropolisRequest request;
    request.starts=starts;request.proposalCovariance=covariance;
    request.dimension=2;request.chains=3;request.draws=128;request.warmup=40;request.seed=17;
    request.logDensity=[](auto point) {return -.5*point[0]*point[0]-.5*point[1]*point[1];};
    const auto byCovariance=metropolis(request);
    check(byCovariance.proposalFactor==std::vector<double>(expectedFactor.begin(),expectedFactor.end()),
          "The known correlated proposal factor did not reconstruct its covariance");
    request.proposalCovariance={};request.proposalFactor=expectedFactor;
    const auto byFactor=metropolis(request);
    check(byFactor.samples==byCovariance.samples&&byFactor.acceptance==byCovariance.acceptance,
          "Equivalent covariance and triangular proposals changed the seeded random walk");

    request.proposalFactor={};request.proposalCovariance=covariance;request.proposalCenter=center;
    request.adapt=false;request.draws=2400;request.warmup=60;
    request.logDensity=[](auto point) {
        // Target covariance is half the proposal covariance and the means differ.
        const auto dx=point[0]-.3,dy=(point[1]+.1-.5*dx)/.5;
        return -dx*dx-dy*dy;
    };
    const auto independent=metropolis(request);
    check(independent.samples==metropolis(request).samples&&
          independent.proposalMultiplier==std::vector<double>({1,1,1}),
          "The Gaussian independence proposal is not fixed and reproducible");
    check(std::abs(independent.mean[0]-.3)<.05&&std::abs(independent.mean[1]+.1)<.04&&
          std::abs(independent.covariance[0]-.5)<.045&&
          std::abs(independent.covariance[1]-.25)<.035&&
          std::abs(independent.covariance[3]-.25)<.035,
          "The independence Hastings correction did not recover the narrower shifted target");

    const auto refused=[&]() {
        try{(void)metropolis(request);}
        catch(const Error& error){return error.kind==ErrorKind::Input;}
        return false;
    };
    const std::array<std::array<double,4>,3> invalid{{{1,.5,.25,.5},{1,.5,.5,.25},{1,2,2,1}}};
    for(const auto& value:invalid) {
        request.proposalCovariance=value;
        check(refused(),"A nonsymmetric, singular or indefinite proposal covariance was accepted");
    }
    request.proposalCovariance=covariance;
    request.proposalFactor=expectedFactor;
    check(refused(),"Covariance and explicit factor were accepted simultaneously");
    request.proposalFactor={};request.adapt=true;
    check(refused(),"Adaptation changed a fixed independence proposal");
}

void studentProposals() {
    const std::array<double,4> starts{-2,-.5,.5,2};
    const std::array<double,1> factor{1},center{0};
    MetropolisRequest request;
    request.starts=starts;request.proposalFactor=factor;request.proposalCenter=center;
    request.chains=4;request.dimension=1;request.draws=2500;request.warmup=20;
    request.proposalDegrees=5;request.adapt=false;request.seed=327;
    request.logDensity=[](auto point){return -3*std::log1p(point[0]*point[0]/5);};
    const auto matched=metropolis(request);
    check(matched.acceptance==std::vector<double>({1,1,1,1})&&
          matched.samples==metropolis(request).samples,
          "A matching Student t independence target did not cancel its Hastings ratio reproducibly");
    check(std::abs(matched.mean[0])<.07&&std::abs(matched.covariance[0]-5./3)<.15,
          "Student t draws disagree with the analytical variance");
    request.proposalCenter={};request.warmup=400;request.adapt=true;
    const auto walk=metropolis(request);
    check(std::abs(walk.mean[0])<.13&&std::abs(walk.covariance[0]-5./3)<.35&&
          walk.diagnosticsAvailable[0]==1,
          "The symmetric Student t random walk did not recover the target distribution");
    request.proposalDegrees=65;
    bool refused=false;
    try{(void)metropolis(request);}
    catch(const Error& error){refused=error.kind==ErrorKind::Input;}
    check(refused,"Unsupported Student t degrees of freedom were accepted");
}

void coordinateSlice() {
    const std::array<double,6> starts{-1,-1,0,0,1,1};
    const std::array<double,4> widths{1,0,0,.7};
    MetropolisRequest request;
    request.slice=true;
    request.adapt=false;
    request.starts=starts;request.proposalFactor=widths;
    request.dimension=2;request.chains=3;request.draws=2200;request.warmup=200;request.seed=8217;
    request.logDensity=[](auto point)->std::optional<double> {
        const auto x=point[0],dy=point[1]-.7*x;
        return -.5*x*x-.125*x*x*x*x-dy*dy/.4;
    };
    const auto fit=metropolis(request);
    const auto v=quadratureVariance();
    check(std::abs(fit.mean[0])<.07&&std::abs(fit.mean[1])<.07&&
          std::abs(fit.covariance[0]-v)<.07&&std::abs(fit.covariance[1]-.7*v)<.07&&
          std::abs(fit.covariance[3]-(.49*v+.2))<.07,
          "Coordinate slice sampling disagrees with the correlated non-Gaussian benchmark");
    check(fit.rhat[0]<1.06&&fit.rhat[1]<1.06&&fit.bulkEss[0]>100&&fit.bulkEss[1]>100,
          "Coordinate slice mixing diagnostics failed on the benchmark");
    request.predictionSize=1;request.predictiveNormals=1;
    request.predict=[](auto input,auto output){output[0]=input[0]+input[2];};
    const auto predictive=metropolis(request);
    check(predictive.samples==fit.samples&&predictive.predictiveSamples==metropolis(request).predictiveSamples,
          "Slice prediction changed proposal streams or replay");

    const std::array<double,2> uniformStarts{.2,.8};
    const std::array<double,1> largeWidth{100},low{0},high{1};
    request.dimension=1;request.chains=2;request.starts=uniformStarts;request.proposalFactor=largeWidth;
    request.lower=low;request.upper=high;request.draws=1800;
    request.predict={};request.predictionSize=0;request.predictiveNormals=0;
    request.logDensity=[](auto)->std::optional<double>{return 0;};
    const auto bounded=metropolis(request);
    check(std::abs(bounded.mean[0]-.5)<.025&&std::abs(bounded.covariance[0]-1./12)<.01&&
          std::all_of(bounded.samples.begin(),bounded.samples.end(),[](double x){return x>=0&&x<=1;}),
          "Clipping a slice bracket distorted a bounded uniform posterior");
    const auto refuses=[&](ErrorKind kind) {
        try{(void)metropolis(request);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    request.logDensity=[](auto)->std::optional<double>{return 1e100;};
    const auto shifted=metropolis(request);
    check(shifted.samples==bounded.samples,
          "An additive log-density constant changed the coordinate slice samples");
    request.lower={};request.upper={};request.sliceMaximumShrinks=1;
    request.logDensity=[](auto point)->std::optional<double>{
        if(point[0]<0||point[0]>1)return {};
        return 0;
    };
    check(refuses(ErrorKind::Resource),"An exhausted slice shrink budget returned a biased sample");
    request.sliceMaximumShrinks=1024;request.maximumWork=1;
    check(refuses(ErrorKind::Resource),"Slice sampling ignored its work limit");
    request.cancelled=[] {return true;};
    check(refuses(ErrorKind::Cancelled),"Slice sampling ignored cancellation");
    request.cancelled={};request.maximumWork=50'000'000;
    const std::array<double,2> hugeStarts{1e100,1e100};
    const std::array<double,1> tinyWidth{1e-100};
    request.starts=hugeStarts;request.proposalFactor=tinyWidth;
    request.logDensity=[](auto)->std::optional<double>{return 0;};
    check(refuses(ErrorKind::Arithmetic),"A collapsed slice bracket silently returned a frozen chain");
    request.starts=uniformStarts;request.proposalFactor=largeWidth;request.adapt=true;
    check(refuses(ErrorKind::Input),"Slice sampling accepted random-walk adaptation options");
}

void rejectionAndDiagnostics() {
    const std::array<double,2> starts{.25,.5};
    const std::array<double,1> factor{1e100},lower{0},upper{1};
    MetropolisRequest request;
    request.starts=starts;request.proposalFactor=factor;request.lower=lower;request.upper=upper;
    request.dimension=1;request.chains=2;request.draws=32;request.warmup=0;request.seed=4;
    request.logDensity=[](auto){return 0.;};
    const auto stalled=metropolis(request);
    check(stalled.outsideSupport==64&&stalled.acceptance==std::vector<double>({0,0}),
          "Hard-support proposals were not rejected before target evaluation");
    check(stalled.diagnosticsAvailable.at(0)==0&&stalled.bulkEss.at(0)==0,
          "Stalled chains were assigned valid mixing diagnostics");
    const auto refused=[&](ErrorKind kind) {
        try{(void)metropolis(request);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    const std::array<double,2> badStart{.25,2};
    request.starts=badStart;
    check(refused(ErrorKind::Input),"A starting point outside support was accepted");
    request.starts=starts;
    request.logDensity=[](auto)->std::optional<double>{return {};};
    check(refused(ErrorKind::Input),"An explicitly excluded starting point was accepted");
    request.logDensity=[](auto){return std::numeric_limits<double>::quiet_NaN();};
    check(refused(ErrorKind::Arithmetic),"A NaN was silently treated as a support rejection");
    request.logDensity=[](auto){return 0.;};
    request.maximumWork=1;
    check(refused(ErrorKind::Resource),"Sampler ignored its work budget");
    request.cancelled=[] {return true;};
    check(refused(ErrorKind::Cancelled),"Sampler ignored cancellation");
}
}

#include "hamiltonian_bayes_tests.inc"

int main() {
    try {posteriorAndPredictive();correlatedCoordinates();gaussianProposalCovariance();studentProposals();coordinateSlice();rejectionAndDiagnostics();hamiltonianBayesTests();return 0;}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}