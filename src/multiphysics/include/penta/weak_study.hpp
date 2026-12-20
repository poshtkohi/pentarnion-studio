#pragma once
#include "weak.hpp"
#include "coupling_map.hpp"

namespace penta::mp {
// Names are unique across components. Each block has its own mesh, laws
// and parameter namespace. Links use physical coordinates in metres.
struct WeakBlock { Component component; WeakPlan plan; };
struct WeakLink {
    std::string source,target;
    double rate=1;
    std::string mode="exchange"; // exchange, one_way, mean
    std::string sourceBoundary{},targetBoundary{};
};
struct WeakStudy {
    std::vector<WeakBlock> blocks;
    std::vector<WeakLink> links;
    NonlinearPlan solver;
    std::vector<double> times;   // empty for equilibrium
    bool adaptive=false, checkTangent=false;
    double rtol=1e-3,atol=1e-7;
    std::size_t maxSteps=2000;
    std::string continuation;   // declared parameter, in its native units
    std::vector<double> parameters;
    std::string sensitivity;    // centred re-solves, final state per unit parameter
    double increment=0;
    std::map<std::string,std::vector<double>> restart;
};
struct WeakSnapshot {
    double time=0, parameter=0;
    NonlinearResult solve;
    std::vector<double> residual,linkRates,linkDefects;
    double tangentError=0;
};
struct WeakSeries {
    std::vector<Space> spaces;
    std::vector<std::size_t> offsets;
    std::vector<double> weights,sensitivity;
    std::vector<WeakSnapshot> frames;
    std::size_t steps=0,rejected=0;
};
WeakSeries solveWeakStudy(const WeakStudy&,const Check& check={});
} // namespace penta::mp
