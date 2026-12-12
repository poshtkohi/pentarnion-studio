#include "inference/gaussian_bayes.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <numbers>

namespace {
using namespace penta::inference::bayes;
void check(bool valid,const char* failure) {
    if(!valid)throw std::runtime_error(failure);
}

void hierarchyRegression() {
    const std::array<double,1> zero{0},unit{1},a{2},b{4};
    const GaussianGroupedDesign one{unit,unit,unit,1};
    std::array<GaussianExperiment,2> groups{{{one,a},{one,b}}};
    GaussianHierarchyRequest request{zero,unit,unit,1,groups,{},{}};
    std::uint64_t charged=0;
    request.control.charge=[&](std::size_t units){charged+=units;};
    const auto fit=gaussianHierarchy(request);
    const auto& trained=fit.posterior;
    const auto close=[](double a,double b){return std::abs(a-b)<1e-13;};
    check(trained.work==charged&&charged>0,"Hierarchy work or its accounting is incomplete.");
    check(fit.experimentOffsets==std::vector<std::size_t>{1,2,3}&&
        trained.mean.size()==3&&close(trained.mean[0],1.5)&&
        close(trained.mean[1],.25)&&close(trained.mean[2],1.25),
        "Shared and local effects disagree with the analytic random-intercept posterior.");
    check(fit.sharedCovariance.size()==1&&close(fit.sharedCovariance[0],.5)&&
        close(trained.covariance[1],-.25)&&close(trained.covariance[4],.625)&&close(trained.covariance[5],.125),
        "The joint covariance lost posterior dependence among shared and local effects.");
    check(close(trained.predictiveMean[0],1.75)&&close(trained.predictiveMean[1],2.75)&&
        close(trained.predictiveCovariance[0],1.625)&&close(trained.predictiveCovariance[1],.125),
        "A repeat experiment must retain the local effect conditioned on its observations.");
    check(close(trained.logEvidence,-.5*(2*std::log(2*std::numbers::pi)+std::log(8.)+5.5)),
        "The hierarchical evidence differs from the analytic marginal data density.");

    request.prediction=one;
    const auto next=gaussianHierarchy(request).posterior;
    check(next.covariance.size()==9&&next.mean.size()==3&&close(next.predictiveMean[0],1.5)&&
        close(next.predictiveCovariance[0],2.5)&&close(next.logEvidence,trained.logEvidence),
        "Prediction of a held-out experiment lost its fresh local or observation variance.");
    const std::array<double,2> twin{1,1};
    request.prediction={twin,twin,{},2};
    const auto latent=gaussianHierarchy(request).posterior;
    check(latent.predictiveCovariance.size()==4&&close(latent.predictiveCovariance[1],1.5),
        "The noiseless prediction must permit rank deficiency and share its fresh local effect.");

    // Observation blocks may have different sizes, with correlated noise within a block.
    const std::array<double,2> firstData{2,3};
    const std::array<double,4> correlated{1,.25,.25,2};
    const std::array<double,9> fullDesign{1,1,0,1,1,0,1,0,1};
    const std::array<double,9> fullNoise{1,.25,0,.25,2,0,0,0,1};
    const std::array<double,9> prior{1,0,0,0,1,0,0,0,1};
    const std::array<double,3> means{0,0,0},data{2,3,4};
    groups[0]={{twin,twin,correlated,2},firstData};
    request.prediction={};
    const auto correlatedFit=gaussianHierarchy(request);
    const auto manual=gaussianUpdate({means,prior,data,{fullDesign,fullNoise,3},{},{}});
    check(correlatedFit.experimentOffsets==std::vector<std::size_t>{1,3,4}&&
        correlatedFit.posterior.covariance==manual.covariance&&correlatedFit.posterior.mean==manual.mean,
        "Ragged experiment offsets or block noise semantics differ from the equivalent direct model.");

    auto refuses=[&](ErrorKind kind) {
        try {(void)gaussianHierarchy(request);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    const std::array<double,4> singular{1,1,1,1};
    groups[0].design.noise=singular;
    check(refuses(ErrorKind::Input),"A singular within-experiment covariance was accepted.");
    groups[0].design.noise=correlated;
    request.control.maximumWork=1;
    check(refuses(ErrorKind::Resource),"The hierarchical update exceeded its work allowance.");
    request.control.maximumWork=100000;
    request.control.cancelled=[] {return true;};
    check(refuses(ErrorKind::Cancelled),"The hierarchical update ignored cancellation.");
}

void quadraticShapleyRegression() {
    const std::array zero{0.,0.},noncentral{1.,-.25};
    const std::array covariance{1.,.5,.5,1.},square{1.,0.,0.,0.};
    const auto close=[](double x,double expected){return std::abs(x-expected)<1e-12;};
    const auto centered=gaussianShapleyQuadratic(zero,covariance,zero,square,{});
    check(close(centered.responseVariance,2)&&close(centered.effects[0],31./32)&&close(centered.effects[1],1./32),
        "Correlated Gaussian proxy effect disagrees with the fourth-power correlation formula.");
    std::uint64_t charged=0;
    GaussianControl control;
    control.charge=[&](std::size_t n){charged+=n;};
    const auto shifted=gaussianShapleyQuadratic(noncentral,covariance,zero,square,control);
    check(close(shifted.responseVariance,6)&&close(shifted.effects[0],29./32)&&
        close(shifted.varianceContributions[1],9./16)&&shifted.work==charged&&charged>0,
        "A nonzero input mean dropped the induced linear term or charged incorrect work.");
    check(close(shifted.efficiencyResidual,0)&&close(shifted.monotonicityDefect,0)&&shifted.subsets==4,
        "The quadratic Shapley allocation failed its efficiency or monotonicity check.");

    const std::array uneven{4.,1.,1.,1.},interaction{1.,1.,1.,1.};
    const auto combined=gaussianShapleyQuadratic(zero,uneven,zero,interaction,{});
    check(close(combined.responseVariance,98)&&close(combined.effects[0],1153./1568)&&
          close(combined.effects[1],415./1568),
          "Unequal correlated inputs disagree with the analytic conditional Gaussian square.");
    const std::array independent{2.,0.,0.,3.},mixed{0.,.5,.5,0.};
    const auto product=gaussianShapleyQuadratic(zero,independent,zero,mixed,{});
    check(close(product.responseVariance,6)&&close(product.effects[0],.5)&&close(product.effects[1],.5),
        "An independent Gaussian cross term did not allocate its pure interaction equally.");
    const std::array<double,3> zero3{0,0,0},linear3{0,0,2};
    const std::array<double,9> blocks{1,.5,0,.5,1,0,0,0,4},square3{1,0,0,0,0,0,0,0,0};
    const auto additive=gaussianShapleyQuadratic(zero3,blocks,linear3,square3,{});
    check(close(additive.responseVariance,18)&&close(additive.varianceContributions[0],31./16)&&
          close(additive.varianceContributions[1],1./16)&&close(additive.varianceContributions[2],16),
          "A correlated two-input quadratic block changed the attribution of an independent third input.");
    const std::array linear{1.,2.};
    const std::array noInteraction{0.,0.,0.,0.};
    const auto affine=gaussianShapleyQuadratic(noncentral,covariance,linear,noInteraction,{});
    const auto legacy=gaussianShapley(linear,covariance,{});
    check(close(affine.responseVariance,legacy.responseVariance)&&close(affine.effects[0],legacy.effects[0]),
        "The quadratic workflow disagrees with the existing linear limit.");

    const auto rejects=[&](std::span<const double> c,std::span<const double> a,ErrorKind kind) {
        try{(void)gaussianShapleyQuadratic(zero,c,zero,a,control);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    const std::array singular{1.,1.,1.,1.},asymmetric{1.,.25,.5,1.};
    check(rejects(singular,square,ErrorKind::Input)&&rejects(covariance,asymmetric,ErrorKind::Input)&&
          rejects(covariance,noInteraction,ErrorKind::Input),
          "Singular covariance, asymmetric coefficients, or a constant response was accepted.");
    control.maximumWork=1;
    check(rejects(covariance,square,ErrorKind::Resource),"Quadratic Shapley ignored the work limit.");
    control.maximumWork=10000;
    std::size_t polls=0;
    control.cancelled=[&]{return ++polls==2;};
    check(rejects(covariance,square,ErrorKind::Cancelled),"Quadratic Shapley ignored cancellation in subset enumeration.");
}

void shapleyRegression() {
    const std::array correlated{1.,.5,.5,1.};
    const std::array response{1.,2.};
    GaussianControl control;
    std::uint64_t charged=0;
    control.charge=[&](std::size_t units){charged+=units;};
    const auto result=gaussianShapley(response,correlated,control);
    check(result.work==charged&&charged>0,"Gaussian Shapley work accounting is inconsistent");
    check(result.subsets==4&&std::abs(result.responseVariance-7.)<1e-13,
          "Gaussian Shapley response variance or subset count is incorrect");
    check(std::abs(result.effects[0]-19./56)<1e-13&&std::abs(result.effects[1]-37./56)<1e-13,
          "Correlated Gaussian Shapley effects do not match the analytic two-input result");
    check(std::abs(result.varianceContributions[0]-19./8)<1e-13&&
          std::abs(result.varianceContributions[1]-37./8)<1e-13&&
          std::abs(result.efficiencyResidual)<1e-13&&result.monotonicityDefect<1e-13,
          "Gaussian Shapley contributions do not partition response variance");

    const std::array independent{4.,0.,0.,0.,9.,0.,0.,0.,16.};
    const std::array independentResponse{1.,2.,3.};
    const auto additive=gaussianShapley(independentResponse,independent,{});
    check(std::abs(additive.varianceContributions[0]-4.)<1e-13&&
          std::abs(additive.varianceContributions[1]-36.)<1e-13&&
          std::abs(additive.varianceContributions[2]-144.)<2e-13,
          "Independent linear inputs did not retain their exact variance contributions");

    const std::array singleInput{4.}, singleResponse{2.};
    const auto single=gaussianShapley(singleResponse,singleInput,{});
    check(single.effects[0]==1&&single.responseVariance==16&&single.subsets==2,
          "Single-input Gaussian response has incorrect Shapley effect");

    const std::array proxyCovariance{1.,.8,.8,1.};
    const std::array directResponse{1.,0.};
    const auto proxy=gaussianShapley(directResponse,proxyCovariance,{});
    check(std::abs(proxy.effects[0]-.68)<1e-13&&std::abs(proxy.effects[1]-.32)<1e-13,
          "The correlated input with zero coefficient should explain shared variance");

    const auto refuses=[&](std::span<const double> beta,std::span<const double> sigma,ErrorKind expected) {
        try {(void)gaussianShapley(beta,sigma,control);}
        catch(const Error& error){return error.kind==expected;}
        return false;
    };
    const std::array singular{1.,1.,1.,1.}, asymmetric{1.,.2,.5,1.};
    const std::array zero{0.,0.};
    check(refuses(response,singular,ErrorKind::Input)&&refuses(response,asymmetric,ErrorKind::Input),
          "Gaussian Shapley accepted a singular or asymmetric covariance");
    check(refuses(zero,correlated,ErrorKind::Input),"Gaussian Shapley accepted a constant response");
    control.maximumWork=1;
    check(refuses(response,correlated,ErrorKind::Resource),"Gaussian Shapley ignored its work limit");
    control.maximumWork=100'000'000;
    unsigned polls=0;
    control.cancelled=[&polls] {return ++polls==3;};
    check(refuses(response,correlated,ErrorKind::Cancelled),"Gaussian Shapley did not cancel after beginning enumeration");
}

void scheduleRegression() {
    const std::array<double,4> prior{1,0,0,1};
    const std::array<double,6> design{1,0,1,0,0,1},zero{};
    const std::array<double,9> noise{1,.5,0,.5,1,.5,0,.5,1};
    const GaussianObservation pool{design,noise,3};
    const auto winner=gaussianSchedule(prior,2,pool,2,{});
    check(winner.indices==std::vector<std::size_t>{2,3}&&winner.schedulesChecked==3,
        "Correlated Gaussian schedule missed the optimal pair.");
    check(std::abs(winner.information-.5*std::log(5.))<1e-13&&
        std::abs(winner.runnerUpInformation-std::log(2.))<1e-13,
        "Gaussian schedule ranked the pairs with the wrong marginal noise covariance.");
    const auto whole=gaussianSchedule(prior,2,pool,3,{});
    check(whole.indices==std::vector<std::size_t>{1,2,3}&&whole.schedulesChecked==1,
        "A complete observation schedule should have exactly one candidate.");
    const auto tied=gaussianSchedule(prior,2,{zero,noise,3},2,{});
    check(tied.indices==std::vector<std::size_t>{1,2}&&tied.information==0&&tied.runnerUpInformation==0,
        "Exact ties should retain the first lexicographic schedule.");
    auto rejects=[&](const GaussianObservation& observations,std::size_t count,
                     const GaussianControl& settings,ErrorKind kind) {
        try {(void)gaussianSchedule(prior,2,observations,count,settings);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    const std::array<double,9> invalidNoise{1,1,0,1,1,0,0,0,1};
    check(rejects({design,invalidNoise,3},2,{},ErrorKind::Input),"Singular noise should fail even if an individual subset is usable.");
    check(rejects(pool,2,{1,{},{}},ErrorKind::Resource),"Gaussian schedule ignored its work limit.");
    check(rejects(pool,2,{100000,[]{return true;},{}},ErrorKind::Cancelled),"Gaussian schedule ignored cancellation.");
    check(rejects({{}, {}, 30},15,{},ErrorKind::Resource),"The combination bound should prevent an excessive search.");
}

void regression() {
    const std::array<double,2> mean{0,0},data{1,-1},prediction{1,1};
    const std::array<double,4> identity{1,0,0,1},noise{2,1,1,2};
    const std::array<double,1> predictionNoise{.25};
    GaussianRequest request{mean,identity,data,{identity,noise,2},{prediction,predictionNoise,1},{}};
    std::uint64_t charged=0;
    request.control.charge=[&](std::size_t work){charged+=work;};
    const auto result=gaussianUpdate(request);
    check(result.work==charged&&charged>0,"Gaussian update did not account for work");
    check(std::abs(result.mean[0]-.5)<1e-13&&std::abs(result.mean[1]+.5)<1e-13,
          "Gaussian posterior mean missed the exact correlated benchmark");
    check(std::abs(result.covariance[0]-.625)<1e-13&&std::abs(result.covariance[1]-.125)<1e-13,
          "Gaussian posterior covariance missed the exact benchmark");
    check(std::abs(result.predictiveCovariance[0]-1.75)<1e-13,
          "Predictive covariance missed posterior or future noise");
    check(std::abs(result.logEvidence+.5*(2*std::log(2*std::numbers::pi)+std::log(8.)+1))<1e-13,
          "Gaussian marginal likelihood is not normalized");
    check(std::abs(result.informationGain-.5*std::log(8./3))<1e-13,
          "Correlated expected information gain missed the exact benchmark");

    const std::array<double,4> singular{1,1,1,1},asymmetric{1,.2,.4,1};
    const auto refused=[&](ErrorKind kind) {
        try {(void)gaussianUpdate(request);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    request.observation.noise=singular;
    check(refused(ErrorKind::Input),"Singular likelihood covariance was accepted");
    request.observation.noise=asymmetric;
    check(refused(ErrorKind::Input),"Asymmetric likelihood covariance was accepted");
    request.observation.noise=noise;
    request.control.maximumWork=1;
    check(refused(ErrorKind::Resource),"Gaussian work allowance was ignored");
    request.control.cancelled=[] {return true;};
    check(refused(ErrorKind::Cancelled),"Gaussian cancellation was ignored");

    const std::array<double,2> weak{1,0},strong{2,0};
    const std::array<double,1> normal{1};
    const std::array<GaussianObservation,2> designs{{{weak,normal,1},{strong,normal,1}}};
    const auto design=gaussianDesign(identity,2,designs,{});
    check(design.bestIndex==2&&std::abs(design.information[1]-.5*std::log(5.))<1e-13,
          "Gaussian design did not recover the analytic finite-candidate ranking");
}
}

int main() {
    try {regression();shapleyRegression();scheduleRegression();hierarchyRegression();quadraticShapleyRegression();return 0;}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}