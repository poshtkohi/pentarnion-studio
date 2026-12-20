#pragma once
#include "interfaces.hpp"
#include "idas.hpp"

namespace penta::mp {
// Thresholds refer to the finite element integral mean of a scalar field (SI).
// Scheduled actions specify a time in seconds and optional repetition.
// The value is in the declared parameter unit, like Parameter::value.
struct ParameterEvent {
    std::string name,parameter,field;
    double value=0,time=0,period=0,threshold=0;
    int direction=0;
};
struct StudyPlan {
    std::optional<TimeOptions> fixed;
    std::optional<AdaptiveOptions> adaptive;
    std::vector<ParameterEvent> events;
    std::vector<std::vector<double>> initial; // node values per real coordinate
    bool restarting=false; // state already includes actions at start
};
struct StudyResult {
    TransientSolution solution;
    AdaptiveReport diagnostics;
    std::vector<Parameter> parameters;
};
// Empty plan runs a stationary domain study. A state restart begins with
// fresh time integration history and reinitialises the algebraic variables.
StudyResult solveStudy(const Model&,const SystemStudy&,const StudyPlan&,const Check& check={});
} // namespace penta::mp
