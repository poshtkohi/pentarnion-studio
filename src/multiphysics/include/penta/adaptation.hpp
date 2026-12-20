#pragma once
#include "convergence.hpp"
#include "high_order.hpp"
#include "projection.hpp"

namespace penta::mp {
struct Adaptation {
    Discretization space;
    std::vector<double> times{}; // strictly interior checkpoints, seconds
    bool hp=false; // local h and p choices, orders 1 and 2
    SpatialOptions control;
};
struct Change {
    double time{};
    std::size_t before{},after{},oldDofs{},newDofs{},marked{};
};
struct HpLevel {
    std::size_t linear{},quadratic{},split{},raised{};
    double goal{};
};
struct AdaptiveStudy : SpatialResult {
    Discretization space;
    std::vector<Change> changes;
    std::vector<HpLevel> hp;
    std::vector<double> goalIndicators; // per volume cell, absolute contributions
};
// Whole-interval spatial comparison. When compare=false, solve once or
// continue through each requested mesh-change time with fresh time history.
AdaptiveStudy solveAdaptiveMesh(const Model&,const SystemStudy&,const StudyPlan&,
                                const Adaptation&,bool compare=false,const Check& check={});

// Conforming piecewise linear sampling for presentation. The numerical
// result continues to own all DOFs and its unmodified integration geometry.
struct DisplayGrid {
    std::vector<Point> points;
    std::vector<double> values;
    std::vector<std::array<std::size_t,3>> faces;
    std::vector<std::array<std::size_t,2>> lines;
};
DisplayGrid sampleSpace(const Space&,std::span<const double>,const Check& check={});
std::vector<double> probeSeries(const Space&,std::span<const double>,std::size_t frames,
                                const Point&,const Check& check={});
std::vector<double> traceSpace(const Space&,const Domain& side,std::span<const double>,
                               bool edgeSamples,const Check& check={});
double spaceFlux(const Domain&,const Domain& side,std::span<const std::array<double,4>>,const Check& check={});
} // namespace penta::mp
