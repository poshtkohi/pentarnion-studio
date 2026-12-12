#include "ode/geometric_ito.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::ode::ito;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

GeometricRequest input() {
    GeometricRequest request;
    request.rate=.25;
    request.volatility=.3;
    request.initial=-2;
    request.duration=1.5;
    request.steps=8;
    request.paths=4096;
    request.seed=2026;
    return request;
}

void verifyDistribution() {
    const auto q=input();
    const auto a=solveGeometric(q);
    const auto mean=q.initial*std::exp(q.rate*q.duration);
    const auto second=q.initial*q.initial*std::exp((2*q.rate+q.volatility*q.volatility)*q.duration);
    check(std::abs(a.exactMean-mean)<1e-13&&std::abs(a.exactVariance-(second-mean*mean))<1e-13,
        "Incorrect exact first or second moment.");
    check(std::abs(a.mean-mean)<.06&&std::abs(a.sampleVariance-a.exactVariance)<.15,
        "Fixed-seed ensemble misses the lognormal population moments.");
    check(a.times.front()==0&&a.times.back()==q.duration&&a.values.size()==(q.steps+1)*q.paths,
        "Incorrect exact-transition output layout.");
    for(std::size_t path=0;path<q.paths;++path) {
        const auto recovered=std::log(a.terminal[path]/q.initial)-
            ((q.rate-q.volatility*q.volatility/2)*q.duration+q.volatility*a.brownianTerminal[path]);
        check(a.terminal[path]<0&&std::abs(recovered)<1e-14,
            "A trajectory violated the Itô log-state identity or crossed zero.");
        check(a.terminal[path]==a.values[q.steps*q.paths+path],"A terminal state disagrees with its trajectory.");
    }
}

void verifyStreamAndLimits() {
    auto q=input();
    q.paths=3;
    const auto initial=solveGeometric(q);
    const auto repeat=solveGeometric(q);
    check(initial.values==repeat.values&&initial.brownianTerminal==repeat.brownianTerminal,
        "Fixed-seed paths are not reproducible.");
    q.paths=4;
    auto more=solveGeometric(q);
    for(std::size_t step=0;step<=q.steps;++step)
        for(std::size_t path=0;path<3;++path)
            check(initial.values[step*3+path]==more.values[step*4+path],
                "Increasing path count changed an existing stream.");
    q.seed++;
    check(solveGeometric(q).terminal!=more.terminal,"Changing the seed had no effect.");
    q.seed--;
    q.volatility=0;
    const auto deterministic=solveGeometric(q);
    check(deterministic.terminal.front()==deterministic.exactMean&&deterministic.exactVariance==0&&
        deterministic.sampleVariance==0&&deterministic.brownianTerminal==more.brownianTerminal,
        "Zero volatility did not preserve exact deterministic growth and the seeded signal.");
    q.initial=0;
    q.volatility=5;
    const auto absorbed=solveGeometric(q);
    check(absorbed.terminal==std::vector<double>(q.paths,0)&&absorbed.exactMean==0&&absorbed.exactVariance==0,
        "Zero is an absorbing state.");

    const auto reject=[&](ErrorKind kind) {
        bool matched=false;
        try{(void)solveGeometric(q);}
        catch(const Error& error){matched=error.kind==kind;}
        check(matched,"An invalid geometric Itô request did not report its cause.");
    };
    q.maximumUpdates=1;
    reject(ErrorKind::Resource);
    q.maximumUpdates=100000;
    std::size_t charged=0,checks=0;
    q.charge=[&](std::size_t work){charged+=work;};
    q.cancelled=[&]{return ++checks>2;};
    reject(ErrorKind::Cancelled);
    check(charged==q.steps*q.paths,"The full transition budget was not charged deterministically.");
    q.cancelled={};
    q.volatility=-1;
    reject(ErrorKind::Arguments);
    q.volatility=0;
    q.initial=1;
    q.rate=1500;
    reject(ErrorKind::Arithmetic);
    q.rate=-1500;
    reject(ErrorKind::Arithmetic);
    q.rate=0;
    q.duration=std::numeric_limits<double>::denorm_min();
    reject(ErrorKind::Arguments);
}

}

int main() {
    try {
        verifyDistribution();
        verifyStreamAndLimits();
        std::cout<<"Geometric Ito transition, moments and reproducibility passed.\n";
        return 0;
    } catch(const std::exception& exception) {
        std::cerr<<exception.what()<<'\n';
        return 1;
    }
}
