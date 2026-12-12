#include "inference/discrete_bayes.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using namespace penta::inference::bayes;
void check(bool ok,const char* reason) { if(!ok)throw std::runtime_error(reason); }
void near(double a,double b,const char* reason) { check(std::abs(a-b)<3e-14,reason); }

void coinWithOneSuccess() {
    const std::vector<double> prior{1,1},likelihood{std::log(.25),std::log(.75)},theta{.25,.75};
    Request q;
    q.prior=prior;
    q.logLikelihood=likelihood;
    q.candidates=theta;
    q.candidateColumns=1;
    const auto result=update(q);
    near(result.posterior[0],.25,"Posterior for the low-bias coin is wrong.");
    near(result.posterior[1],.75,"Posterior for the high-bias coin is wrong.");
    near(result.logEvidence,std::log(.5),"Evidence uses unnormalized prior weights.");
    near(result.mean[0],.625,"Posterior mean is wrong.");
    near(result.covariance[0],.046875,"Posterior variance is wrong.");
    near(result.effectiveCount,1/.625,"Inverse quadratic concentration is wrong.");
    near(result.entropy,-.25*std::log(.25)-.75*std::log(.75),"Entropy is wrong.");
    check(result.mapIndex==2&&result.normalizationError<3e-14&&result.eligible==2,
          "MAP or normalization diagnostics are inconsistent.");

    const std::vector<double> mask{1,0};
    q.impossible=mask;
    const auto excluded=update(q);
    check(excluded.posterior[0]==0&&excluded.posterior[1]==1&&excluded.eligible==1,
          "An impossible candidate retained posterior mass.");
    near(excluded.logEvidence,std::log(.375),"Masked likelihood incorrectly changed the normalized prior.");
    check(excluded.covariance[0]==0&&excluded.mean[0]==.75,"Degenerate moments are wrong.");
}

void extremeOffsetsAndCovariance() {
    const std::vector<double> prior{1,3},likelihood{-1e300,-1e300},coords{1,-1,3,1};
    Request q;
    q.prior=prior;
    q.logLikelihood=likelihood;
    q.candidates=coords;
    q.candidateColumns=2;
    const auto result=update(q);
    near(result.posterior[0],.25,"A huge common log offset erased a prior ratio.");
    near(result.posterior[1],.75,"A huge common log offset erased a prior ratio.");
    check(result.logEvidence==-1e300,"Common likelihood shift was lost in the evidence.");
    near(result.mean[0],2.5,"Two-dimensional mean has wrong coordinate order.");
    near(result.mean[1],.5,"Two-dimensional mean has wrong coordinate order.");
    for(auto entry:result.covariance)near(entry,.75,"Cross-covariance is inconsistent.");

    const std::vector<double> tiny{std::numeric_limits<double>::denorm_min(),
        std::numeric_limits<double>::max(),0},equal{0,0,1000};
    q.prior=tiny;
    q.logLikelihood=equal;
    q.candidates={};
    q.candidateColumns=0;
    const auto extreme=update(q);
    check(extreme.posterior==std::vector<double>({0,1,0})&&extreme.roundedZero==1&&extreme.mapIndex==2,
          "Tiny eligible mass and exact zero prior were not distinguished.");
    const std::vector<double> tie{1,1,1};
    q.prior=tie;
    q.logLikelihood=equal;
    check(update(q).mapIndex==3,"Dominant likelihood index is incorrect.");
    const std::vector<double> flat{0,0,0};
    q.logLikelihood=flat;
    check(update(q).mapIndex==1,"Equal posterior modes did not use first-index order.");
}

void errorContracts() {
    const std::vector<double> prior{1,1},good{0,0},masked{1,1},invalidMask{0,2},negative{0,-1},
        huge{1e300,-1e300};
    Request q;
    q.prior=prior;
    q.logLikelihood=good;
    const auto expect=[](const Request& request,ErrorKind expected) {
        try { (void)update(request); }
        catch(const Error& error) { return error.kind==expected; }
        return false;
    };
    q.impossible=masked;
    check(expect(q,ErrorKind::Input),"Zero evidence was accepted.");
    q.impossible=invalidMask;
    check(expect(q,ErrorKind::Input),"Nonbinary impossible mask was accepted.");
    q.impossible={};
    q.prior=negative;
    check(expect(q,ErrorKind::Input),"Negative prior weights were accepted.");
    q.prior=prior;
    q.candidates=huge;
    q.candidateColumns=1;
    check(expect(q,ErrorKind::Arithmetic),"Unrepresentable variance was accepted.");
    q.candidates={};
    q.candidateColumns=0;
    q.maximumWork=1;
    check(expect(q,ErrorKind::Resource),"Bayesian kernel skipped its resource limit.");
    q.maximumWork=1000;
    int ticks=0;
    q.cancelled=[&]{return ++ticks>3;};
    check(expect(q,ErrorKind::Cancelled),"Bayesian kernel skipped cancellation.");
}
}

void designInformation() {
    const std::vector<double> prior{1,1};
    const std::vector<double> likelihoods{.5,.5,1,0,.5,.5,0,1};
    penta::inference::bayes::DesignRequest request;
    request.prior=prior;
    request.likelihoods=likelihoods;
    request.designs=2;
    request.outcomes=2;
    const auto result=penta::inference::bayes::design(request);
    check(result.bestIndex==2&&std::abs(result.information[0])<1e-15&&
          std::abs(result.information[1]-std::log(2.0))<1e-15&&
          result.expectedEntropy[1]==0&&std::abs(result.predictive[2]-.5)<1e-15,
          "Expected information gain failed uninformative and identifying benchmarks.");
    auto reject=[&](ErrorKind kind) {
        try{(void)penta::inference::bayes::design(request);}
        catch(const Error& error){return error.kind==kind;}
        return false;
    };
    auto malformed=likelihoods;
    malformed[2]=.5;
    request.likelihoods=malformed;
    check(reject(ErrorKind::Input),"A likelihood row with missing probability was accepted.");
    request.likelihoods=likelihoods;
    request.maximumWork=1;
    check(reject(ErrorKind::Resource),"Bayesian design skipped its work budget.");
    request.maximumWork=1000;
    request.cancelled=[] {return true;};
    check(reject(ErrorKind::Cancelled),"Bayesian design skipped cancellation.");
}

void adaptiveInformation() {
    const std::vector<double> prior(6,1.);
    const std::vector<double> table{
        1,0,1,0,1,0,  0,1,1,0,1,0,  0,1,0,1,1,0,
        0,1,0,1,0,1,  0,1,0,1,0,1,  0,1,0,1,0,1
    };
    AdaptiveDesignRequest request;
    request.design.prior=prior;
    request.design.likelihoods=table;
    request.design.designs=3;
    request.design.outcomes=2;
    const auto greedy=design(request.design);
    const auto adaptive=adaptiveDesign(request);
    check(greedy.bestIndex==3&&adaptive.bestIndex==2&&adaptive.nodeCount==7,
          "The adaptive strategy followed the one-step optimum rather than Bellman look-ahead.");
    near(adaptive.expectedEntropy,std::log(3.)/2,"The adaptive expected entropy is wrong.");
    check(adaptive.policy[8+3]==1&&adaptive.policy[4*8+3]==3,
          "The optimal second experiment did not depend on the reported first outcome.");

    request.horizon=1;
    const auto single=adaptiveDesign(request);
    check(single.bestIndex==greedy.bestIndex,"Horizon one disagrees with ordinary experimental design.");
    for(std::size_t i=0;i<greedy.information.size();++i)
        near(single.rootInformation[i],greedy.information[i],"One-step information is inconsistent.");

    const std::vector<double> binary{1,1},accuracy{.8,.2,.2,.8};
    request.horizon=2;request.design.prior=binary;
    request.design.likelihoods=accuracy;request.design.designs=1;
    const auto rejected=[&](ErrorKind expected) {
        try {(void)adaptiveDesign(request);}
        catch(const Error& error){return error.kind==expected;}
        return false;
    };
    check(rejected(ErrorKind::Input),"An unavailable second experiment was reused.");
    request.repeat=true;
    const auto repeated=adaptiveDesign(request);
    const auto entropy=[](double p){return -p*std::log(p)-(1-p)*std::log(1-p);};
    near(repeated.expectedEntropy,.68*entropy(16./17)+.32*std::log(2.),
         "Two noisy repeated outcomes were evaluated incorrectly.");
    request.maximumPolicyNodes=1;
    check(rejected(ErrorKind::Resource),"Adaptive design ignored its output allowance.");
    request.maximumPolicyNodes=100;
    request.design.maximumWork=20;
    check(rejected(ErrorKind::Resource),"Adaptive design exceeded its configured work allowance.");
    request.design.maximumWork=1000;request.design.cancelled=[] {return true;};
    check(rejected(ErrorKind::Cancelled),"Adaptive design ignored cancellation.");
}

int main() {
    try {
        coinWithOneSuccess();
        extremeOffsetsAndCovariance();
        errorContracts();
        designInformation();
        adaptiveInformation();
        std::cout<<"Verified finite-support evidence, posterior moments, log shifts, limits and cancellation.\n";
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}

