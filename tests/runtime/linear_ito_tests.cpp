#include "ode/linear_ito.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using penta::ode::ito::Error;
using penta::ode::ito::ErrorKind;
using penta::ode::ito::LinearRequest;
using penta::ode::ito::solve;

void check(bool okay,const char* message) {
    if(!okay)throw std::runtime_error(message);
}
template<class Function> void reject(Function function,ErrorKind kind) {
    try {function();}
    catch(const Error& error) {
        check(error.kind==kind,"The native solver returned the wrong diagnostic class.");
        return;
    }
    throw std::runtime_error("An invalid linear Itô request completed.");
}
LinearRequest setup() {
    LinearRequest request;
    request.rate=-2;
    request.offset=1;
    request.diffusion=.75;
    request.initial=3;
    request.duration=1;
    request.steps=64;
    request.paths=4096;
    request.seed=2026;
    return request;
}
void populationMoments() {
    auto r=setup();
    const auto result=solve(r);
    const double exactMean=.5+2.5*std::exp(-2);
    const double exactVariance=.75*.75*(1-std::exp(-4))/4;
    const double h=1.0/64, multiplier=1-2*h;
    const double discreteMean=.5+2.5*std::pow(multiplier,64);
    const double discreteVariance=.75*.75*h*(1-std::pow(multiplier,128))/(1-multiplier*multiplier);
    check(std::abs(result.exactMean-exactMean)<2e-14&&
          std::abs(result.exactVariance-exactVariance)<2e-14,"Closed-form OU moments are incorrect.");
    check(std::abs(result.eulerMean-discreteMean)<2e-14&&
          std::abs(result.eulerVariance-discreteVariance)<2e-14,"Discrete Euler population moments are incorrect.");
    check(std::abs(result.mean-result.eulerMean)<.025&&
          std::abs(result.sampleVariance-result.eulerVariance)<.015,"Sample moments disagree with the Euler ensemble.");
    long double sum=0;
    for(std::size_t i=0;i<r.paths;++i) {
        const long double diff=result.terminal[i]-result.coarseTerminal[i];
        sum+=diff*diff;
    }
    check(result.coarseFineRms>0&&std::abs(result.coarseFineRms-std::sqrt(sum/r.paths))<1e-14,
          "Measured coupled terminal RMS is incorrect.");
    r.steps=128;
    r.paths=128;
    const auto refined=solve(r);
    check(std::abs(refined.eulerMean-exactMean)<std::abs(result.eulerMean-exactMean)&&
          std::abs(refined.eulerVariance-exactVariance)<std::abs(result.eulerVariance-exactVariance),
          "The refined Euler population moments did not approach the analytical moments.");
}
void stableAnalyticalMean() {
    LinearRequest r;
    r.duration=1;
    r.steps=2;
    r.paths=1;
    r.initial=1;
    for(const double rate:{50.,100.,12000.}) {
        r.rate=rate;
        r.offset=-rate;
        const auto answer=solve(r);
        check(answer.exactMean==1 && answer.exactVariance==0,
              "An unstable exact equilibrium suffered cancellation or false overflow.");
    }
    r.initial=0;
    r.offset=0;
    check(solve(r).exactMean==0,"The identically zero solution overflowed.");
    r.initial=1;
    for(const double rate:{-50.,-100.}) {
        r.rate=rate;
        const auto actual=solve(r).exactMean;
        check(actual>0 && std::abs(actual/std::exp(rate)-1)<2e-15,
              "A representable stable decay rounded to zero or lost relative accuracy.");
    }

    // Independent MPFR oracle at 8192 bits. Load each actual binary64 input
    // with mpfr_set_d, evaluate x*exp(a*t)+(b/a)*expm1(a*t), then mpfr_get_d.
    const auto near=[](double actual,double expected){
        return std::abs(actual/expected-1)<=2*std::numeric_limits<double>::epsilon();
    };
    r.rate=100;
    r.offset=-100;
    r.initial=std::nextafter(1.,2.);
    check(near(solve(r).exactMean,0x1.3494a9b171bf5p+92),
          "An unstable near-equilibrium was frozen or amplified incorrectly.");
    r.rate=1000;
    r.offset=0;
    r.initial=1e-300;
    check(near(solve(r).exactMean,0x1.158d3878a2f84p+446),
          "A scaled exponential overflowed before scaling.");
    r.rate=1e308;
    r.initial=1e308;
    r.duration=1e-313;
    check(near(solve(r).exactMean,0x1.1ccff306129a3p+1023),
          "A finite short-time mean overflowed its initial-drift intermediate.");
    r.duration=1;
    r.rate=1000;
    r.initial=1;
    reject([&]{(void)solve(r);},ErrorKind::Arithmetic);
    r.rate=0;
    r.initial=3;
    r.offset=2;
    check(solve(r).exactMean==5,"Constant drift has the wrong analytical mean.");
    r.rate=1e-12;
    check(near(solve(r).exactMean,0x1.4000000001198p+2),
          "The positive small-exponent mean lost its offset contribution.");
    r.rate=-1e-12;
    check(near(solve(r).exactMean,0x1.3ffffffffee68p+2),
          "The negative small-exponent mean lost its offset contribution.");
}

void deterministicCoupling() {
    auto request=setup();
    request.rate=0;
    request.offset=2;
    request.paths=19;
    request.steps=8;
    const auto first=solve(request), repeated=solve(request);
    check(first.terminal==repeated.terminal&&first.coarseTerminal==repeated.coarseTerminal,
          "The fixed-seed path stream is not repeatable.");
    check(first.coarseFineRms<1e-14,"Additive Brownian increments are not shared by both grids.");
    check(first.terminal[0]!=first.terminal[1],"Separate path streams reused an output.");
    request.paths=20;
    const auto more=solve(request);
    check(std::equal(first.terminal.begin(),first.terminal.end(),more.terminal.begin()),
          "Increasing the number of paths altered the existing streams.");
    request.seed=2027;
    check(solve(request).terminal.front()!=first.terminal.front(),"Changing the seed left the first path unchanged.");
    request.diffusion=0;
    request.rate=-1;
    request.offset=1;
    request.initial=2;
    request.paths=1;
    const auto noiseless=solve(request);
    check(noiseless.sampleVariance==0&&noiseless.exactVariance==0&&
          std::abs(noiseless.terminal[0]-(1+std::pow(7.0/8,8)))<1e-14&&
          std::abs(noiseless.coarseTerminal[0]-(1+std::pow(3.0/4,4)))<1e-14,
          "The deterministic drift limit gives incorrect Euler solutions.");
}
void boundsAndCancellation() {
    auto request=setup();
    request.steps=3;
    reject([&]{(void)solve(request);},ErrorKind::Arguments);
    request.steps=64;
    request.diffusion=-1;
    reject([&]{(void)solve(request);},ErrorKind::Arguments);
    request.diffusion=1;
    request.maximumUpdates=100;
    reject([&]{(void)solve(request);},ErrorKind::Resource);
    request.maximumUpdates=1'000'000;
    std::size_t charges=0,checks=0;
    request.charge=[&](std::size_t count){charges+=count;};
    request.cancelled=[&]{return ++checks>6;};
    reject([&]{(void)solve(request);},ErrorKind::Cancelled);
    check(charges==(request.steps/2)*(3*request.paths+2),"The time-update bound was not charged deterministically.");
}
}

int main() {
    try {
        populationMoments();
        stableAnalyticalMean();
        deterministicCoupling();
        boundsAndCancellation();
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}

