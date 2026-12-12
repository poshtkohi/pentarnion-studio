#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <stdexcept>
#include <vector>

namespace penta::reduction {

enum class ErrorKind { Input, Arithmetic, Resource, Cancelled };

struct Error : std::runtime_error {
    ErrorKind kind;
    Error(ErrorKind kind,const char* message):std::runtime_error(message),kind(kind){}
};

struct GalerkinRequest {
    std::size_t states=0,inputs=0,outputs=0,rank=0,constraints=0;
    std::span<const double> A,B,C,basis,metric,constraintMatrix,constraintValues,anchor,forcing,stateScales;
    double tolerance=1e-10;
    std::size_t maximumWork=10'000'000;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct GalerkinResult {
    std::vector<double> A,B,C,metric,lift,project,anchor,forcing,outputOffset,stateScales;
    double constraintError=0,projectionError=0,energyError=0,metricRcond=0;
    double generatorResidual=0,inputResidual=0,forcingResidual=0;
    std::size_t work=0;
    bool closedSubspace=false;
};

GalerkinResult galerkin(const GalerkinRequest& request);

} // namespace penta::reduction
