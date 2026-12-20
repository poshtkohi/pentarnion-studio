#pragma once
#include "high_order.hpp"
#include "spaces.hpp"

namespace penta::mp {
struct GoalEstimate {
    double correction=0;
    std::vector<double> indicators;
    std::size_t dofs=0;
};
// Evaluate a first-order dual-weighted residual on an enriched grid. Pass
// values interpolated from the original grid, with one vector per expanded
// coordinate. The functional is the mean or integral of one coordinate.
GoalEstimate dualEstimate(const Model&,const SystemStudy&,const Discretization&,
                          const std::vector<std::vector<double>>& lifted,
                          std::size_t coordinate,bool mean,const Check& check={});
} // namespace penta::mp
