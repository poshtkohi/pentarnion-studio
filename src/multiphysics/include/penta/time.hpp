#pragma once
#include <cstddef>
#include <span>
#include <vector>

namespace penta::mp {
using StateView=std::span<const double>;

struct AdaptiveOptions {
    double start=0,end=1,initialStep=0,minStep=0,maxStep=0,rtol=1e-5;
    std::vector<double> atol{1e-8}; // one absolute tolerance or one per DOF
    std::vector<double> outputTimes; // strict stops, endpoints added once
    std::size_t maxSteps=10000,maxEvents=10000;
    int maxNewtonIterations=8,maxInitialIterations=15;
    bool consistent=true; // correct algebraic values and differential rates
    std::size_t maxBytes=512U*1024*1024; // estimated working storage
};

struct AdaptiveReport {
    // One entry per accepted interval. errors is the weighted RMS estimate
    // of local time error for the IDAS step containing the interval.
    std::vector<double> times,steps,errors,iterations,orders,eventTimes;
    std::vector<std::size_t> eventIndices; // zero-based declaration indices
    std::size_t rejected=0,errorFailures=0,convergenceFailures=0;
};

// Validate limits and return the strictly increasing sample times.
std::vector<double> adaptiveTimes(const AdaptiveOptions&,std::size_t dofs);
} // namespace penta::mp
