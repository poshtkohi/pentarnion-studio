#pragma once
#include "mp.hpp"
#include <span>

namespace penta::mp {
// One coordinate = one scalar equation. The cell order and geometry are
// common, but each field can have its own contact traces and periodic DOFs.
struct Sample { double value=0; Point gradient{}; };
struct Partial {
    double sourceValue=0;
    Point sourceGradient{}, fluxValue{};
    Tensor fluxGradient{}; // row-major d flux component / d gradient component
};
struct Response {
    double source=0;
    Point flux{}; // physical flux F, div F = source
    std::vector<Partial> jac; // one partial per input equation
    double jouleDensity=0; // resistive part of the heat source, W/m^3
};
using PointLaw=std::function<void(std::size_t cell,const Point& position,
                                  std::span<const Sample>,std::span<Response>)>;
enum class Coupling { FullyCoupled, Segregated, OneWay };
struct NonlinearOptions {
    Coupling coupling=Coupling::FullyCoupled;
    double tolerance=1e-9;
    double absoluteTolerance=1e-12;
    double relaxation=1;
    std::size_t maxIterations=40;
    std::size_t maxBacktracks=16;
    std::vector<double> scales; // optional positive residual scales per equation
};
struct SystemProblem {
    std::vector<Problem> equations; // each provides mesh, constraints, initial, limits
    PointLaw law; // supplies complete volume terms, replacing constant conductivity and source
    NonlinearOptions options;
    std::vector<std::vector<double>> initial; // optional per-equation nodal guesses
};
struct SystemSolution {
    std::vector<Solution> fields;
    std::vector<std::vector<double>> sources; // cell averages per equation
    std::vector<double> integrals; // integrated sources
    std::vector<double> history; // scaled residual norms, including initial one
    std::size_t iterations=0,backtracks=0;
};
SystemSolution solveCoupled(const SystemProblem&,const Check& check={});
} // namespace penta::mp
