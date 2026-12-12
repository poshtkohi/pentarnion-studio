#pragma once

#include "inference/noise_models.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace penta::ode::ito {

enum class ErrorKind { Arguments, Resource, Arithmetic, Cancelled };

struct Error : std::runtime_error {
    ErrorKind kind;
    Error(ErrorKind kind, const char* message) : std::runtime_error(message), kind(kind) {}
};

struct LinearRequest {
    double rate=0, offset=0, diffusion=0, initial=0, duration=0;
    std::size_t steps=0, paths=0, maximumUpdates=10'000'000;
    std::uint64_t seed=0;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct LinearResult {
    std::vector<double> terminal, coarseTerminal;
    std::size_t updates=0;
    double step=0, mean=0, sampleVariance=0, exactMean=0, exactVariance=0;
    double eulerMean=0, eulerVariance=0, coarseFineRms=0;
    double fineAmplification=0, coarseAmplification=0;
};

inline double finiteValue(long double value) {
    if(!std::isfinite(value)||std::abs(value)>std::numeric_limits<double>::max())
        throw Error(ErrorKind::Arithmetic,"Linear Itô simulation or its moments exceeded binary64 range.");
    return static_cast<double>(value);
}

inline long double exponentialRatio(long double x) {
    return x==0?1:std::expm1(x)/x;
}

namespace detail {
double analyticalMean(double rate,double offset,double initial,double time);
}

inline LinearResult solve(const LinearRequest& r) {
    if(!std::isfinite(r.rate)||!std::isfinite(r.offset)||!std::isfinite(r.diffusion)||r.diffusion<0||
       !std::isfinite(r.initial)||!std::isfinite(r.duration)||r.duration<=0||
       r.steps<2||r.steps>250'000||r.steps%2!=0||r.paths<1||r.paths>100'000)
        throw Error(ErrorKind::Arguments,"Use finite real coefficients, nonnegative diffusion, positive duration, even steps in 2..250000 and paths in 1..100000.");
    const auto cancelled=[&] {
        if(r.cancelled&&r.cancelled())throw Error(ErrorKind::Cancelled,"Linear Itô simulation cancelled.");
    };
    cancelled();
    const auto updatesPerPair=3*r.paths+2;
    if(r.steps/2>std::min<std::size_t>(10'000'000,r.maximumUpdates)/updatesPerPair)
        throw Error(ErrorKind::Resource,"Linear Itô simulation exceeds its time-update budget.");
    const auto updates=(r.steps/2)*updatesPerPair;
    if(r.charge)r.charge(updates);
    cancelled();

    const long double time=r.duration, h=time/r.steps;
    if(static_cast<double>(h)==0)
        throw Error(ErrorKind::Arguments,"The linear Itô step size rounds to zero.");
    const long double rate=r.rate, offset=r.offset, sigma=r.diffusion, initial=r.initial;
    const long double z=rate*time;
    const auto exactMean=detail::analyticalMean(r.rate,r.offset,r.initial,r.duration);
    const auto exactDeviation=sigma==0?0:sigma*std::sqrt(time*exponentialRatio(2*z));
    const long double scaledRate=rate*h, drift=offset*h, noiseScale=sigma*std::sqrt(h);
    const long double multiplier=1+scaledRate;

    LinearResult result;
    result.updates=updates;
    result.step=finiteValue(h);
    result.exactMean=exactMean;
    result.exactVariance=finiteValue(exactDeviation*exactDeviation);
    result.fineAmplification=finiteValue(std::abs(multiplier));
    result.coarseAmplification=finiteValue(std::abs(1+2*scaledRate));

    // The discrete population moments isolate Euler bias from sampling error.
    long double eulerMean=initial,eulerDeviation=0;
    for(std::size_t step=0;step<r.steps;++step) {
        if((step&255u)==0)cancelled();
        eulerMean=std::fma(scaledRate,eulerMean,eulerMean)+drift;
        eulerDeviation=std::hypot(multiplier*eulerDeviation,noiseScale);
    }
    result.eulerMean=finiteValue(eulerMean);
    result.eulerVariance=finiteValue(eulerDeviation*eulerDeviation);

    result.terminal.reserve(r.paths);
    result.coarseTerminal.reserve(r.paths);
    long double sampleMean=0, varianceSum=0, differenceNorm=0;
    for(std::size_t path=0;path<r.paths;++path) {
        cancelled();
        std::mt19937_64 random(inference::noise::mix(r.seed^inference::noise::mix(path)));
        long double fine=initial,coarse=initial;
        for(std::size_t step=0;step<r.steps;step+=2) {
            if((step&255u)==0)cancelled();
            const auto first=sigma==0?0:noiseScale*inference::noise::normal(random);
            const auto second=sigma==0?0:noiseScale*inference::noise::normal(random);
            fine=std::fma(scaledRate,fine,fine)+drift+first;
            fine=std::fma(scaledRate,fine,fine)+drift+second;
            coarse=std::fma(2*scaledRate,coarse,coarse)+2*drift+(first+second);
            if(!std::isfinite(fine)||!std::isfinite(coarse))
                throw Error(ErrorKind::Arithmetic,"A linear Itô trajectory overflowed during a time update.");
        }
        const double terminal=finiteValue(fine);
        const double coarseTerminal=finiteValue(coarse);
        result.terminal.push_back(terminal);
        result.coarseTerminal.push_back(coarseTerminal);
        const auto delta=static_cast<long double>(terminal)-sampleMean;
        sampleMean+=delta/(path+1);
        varianceSum+=delta*(static_cast<long double>(terminal)-sampleMean);
        differenceNorm=std::hypot(differenceNorm,static_cast<long double>(terminal)-coarseTerminal);
    }
    cancelled();
    result.mean=finiteValue(sampleMean);
    if(r.paths>1)result.sampleVariance=finiteValue(std::max(0.0L,varianceSum)/(r.paths-1));
    result.coarseFineRms=finiteValue(differenceNorm/std::sqrt(static_cast<long double>(r.paths)));
    return result;
}
}
