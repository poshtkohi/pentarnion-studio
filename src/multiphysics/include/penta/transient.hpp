#pragma once
#include "coupled.hpp"
#include "surface.hpp"
namespace penta::mp {
enum class TimeMethod { BackwardEuler, BDF2 };
struct TimeOptions {
    double start=0,end=1,step=0.1; // seconds, step is a maximum
    TimeMethod method=TimeMethod::BackwardEuler;
    std::size_t maxSteps=10000,saveEvery=1;
};
using TimedPointLaw=std::function<void(double time,std::size_t cell,const Point&,
                                      std::span<const Sample>,std::span<Response>)>;
struct SurfaceResponse {
    double source=0,exchange=0; // exchange is positive from volume to surface
    double sourceSurface=0,exchangeSurface=0;
    std::vector<double> sourceVolume,exchangeVolume; // derivatives per trace coordinate
};
using SurfaceLaw=std::function<void(double time,const Point&,double surface,
                                    std::span<const double> volume,SurfaceResponse&)>;
struct SurfaceProblem {
    std::vector<std::size_t> facets; // indices into volume mesh boundary
    std::size_t volumeField=0; // zero-based coordinate receiving negative exchange
    double capacity=1,diffusion=0;
    std::vector<double> initial{0}; // uniform or per surface point
    SurfaceLaw law; // optional
};
struct TransientProblem {
    SystemProblem volume;
    std::vector<std::vector<double>> capacity; // per equation, uniform or per cell
    TimedPointLaw law; // optional replacement for volume.law
    std::vector<SurfaceProblem> surfaces;
    TimeOptions time;
};
struct TimeFrame {
    double time=0;
    std::size_t iterations=0,backtracks=0;
    // In volume coordinate order, followed by scalar surface fields.
    std::vector<std::vector<double>> values;
    std::vector<double> stored,exchange,balance; // capacity integral, inward rate and discrete balance defect
};
struct TransientSolution {
    SystemSolution final; // last state for all fields, volumes then surfaces
    std::vector<TimeFrame> frames; // initial, selected steps, final
    std::size_t steps=0,iterations=0,backtracks=0;
};
TransientSolution solveTransient(const TransientProblem&,const Check& check={});
} // namespace penta::mp
