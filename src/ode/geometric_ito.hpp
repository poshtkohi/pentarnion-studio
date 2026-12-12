#pragma once

#include "ode/linear_ito.hpp"

namespace penta::ode::ito {

struct GeometricRequest {
    double rate=0,volatility=0,initial=0,duration=0;
    std::size_t steps=0,paths=0,maximumUpdates=10'000'000;
    std::uint64_t seed=0;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct GeometricResult {
    std::vector<double> times,values,terminal,brownianTerminal;
    std::size_t updates=0;
    double mean=0,sampleVariance=0,exactMean=0,exactVariance=0;
};

inline double geometricMagnitude(long double logarithm) {
    const auto value=finiteValue(std::exp(logarithm));
    if(value==0)throw Error(ErrorKind::Arithmetic,"A nonzero geometric Itô state or moment underflowed binary64.");
    return value;
}

inline GeometricResult solveGeometric(const GeometricRequest& request) {
    const auto& q=request;
    if(!std::isfinite(q.rate)||!std::isfinite(q.volatility)||q.volatility<0||
       !std::isfinite(q.initial)||!std::isfinite(q.duration)||q.duration<=0||
       q.steps<1||q.steps>250'000||q.paths<1||q.paths>100'000)
        throw Error(ErrorKind::Arguments,"Geometric Itô simulation needs finite scalars, nonnegative volatility, positive duration, and bounded sample and path counts.");
    const auto cancelled=[&] {
        if(q.cancelled&&q.cancelled())throw Error(ErrorKind::Cancelled,"Geometric Itô simulation cancelled.");
    };
    cancelled();
    if(q.steps>std::min<std::size_t>(10'000'000,q.maximumUpdates)/q.paths)
        throw Error(ErrorKind::Resource,"Geometric Itô simulation exceeds its update budget.");

    GeometricResult result;
    result.updates=q.steps*q.paths;
    if(q.charge)q.charge(result.updates);
    const long double sigma=q.volatility,rate=q.rate,time=q.duration;
    const auto sigmaSquared=sigma*sigma;
    const auto logDrift=rate-sigmaSquared/2;
    const auto logInitial=q.initial==0?0:std::log(std::abs(static_cast<long double>(q.initial)));
    if(q.initial!=0) {
        const auto logMean=std::fma(rate,time,logInitial);
        result.exactMean=std::copysign(geometricMagnitude(logMean),q.initial);
        if(sigma>0) {
            const auto logFactor=sigmaSquared*time;
            const auto logVarianceFactor=logFactor<50?std::log(std::expm1(logFactor)):
                logFactor+std::log1p(-std::exp(-logFactor));
            result.exactVariance=geometricMagnitude(2*logMean+logVarianceFactor);
        }
    }

    result.times.assign(q.steps+1,0);
    std::vector<long double> squareRootStep(q.steps);
    for(std::size_t i=1;i<=q.steps;++i) {
        if((i&255u)==0)cancelled();
        result.times[i]=static_cast<double>(time*(static_cast<long double>(i)/q.steps));
        const auto step=static_cast<long double>(result.times[i])-result.times[i-1];
        if(!(step>0))throw Error(ErrorKind::Arguments,"Geometric Itô sampling times are indistinguishable in binary64.");
        squareRootStep[i-1]=std::sqrt(step);
    }
    result.values.assign((q.steps+1)*q.paths,q.initial);
    result.terminal.reserve(q.paths);
    result.brownianTerminal.reserve(q.paths);
    long double mean=0,variance=0;
    for(std::size_t path=0;path<q.paths;++path) {
        cancelled();
        std::mt19937_64 random(inference::noise::mix(q.seed^inference::noise::mix(path)));
        long double brownian=0;
        for(std::size_t i=1;i<=q.steps;++i) {
            if((i&255u)==0)cancelled();
            brownian+=squareRootStep[i-1]*inference::noise::normal(random);
            if(q.initial==0)continue;
            const auto logarithm=std::fma(logDrift,static_cast<long double>(result.times[i]),logInitial+sigma*brownian);
            result.values[i*q.paths+path]=std::copysign(geometricMagnitude(logarithm),q.initial);
        }
        const auto terminal=result.values[q.steps*q.paths+path];
        result.terminal.push_back(terminal);
        result.brownianTerminal.push_back(finiteValue(brownian));
        const auto delta=static_cast<long double>(terminal)-mean;
        mean+=delta/(path+1);
        variance+=delta*(static_cast<long double>(terminal)-mean);
    }
    cancelled();
    result.mean=finiteValue(mean);
    if(q.paths>1)result.sampleVariance=finiteValue(std::max(0.0L,variance)/(q.paths-1));
    return result;
}

} // namespace penta::ode::ito
