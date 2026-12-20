#pragma once
#include "advanced.hpp"

namespace penta::mp {
// Orders refer to the declared fields, before algebra/vector coordinate
// expansion. A missing orders vector selects first order throughout.
// Optional per-element orders follow the selected support's element order.
struct Discretization {
    std::vector<int> orders{};
    std::vector<std::vector<int>> localOrders{};
    int quadrature=0; // 0 selects automatic, otherwise degree 4 through 12
};

// Cells and recovered fluxes remain in the original support element order.
// Nodal arrays contain all independent FE DOFs of the corresponding Space,
// with the original vertices first, followed by active edge DOFs.
StudyResult solveHigher(const Model&,const SystemStudy&,const StudyPlan&,
                        const Discretization&,const Check& check={});

struct StationaryLinearization {
    std::vector<double> residual;
    std::vector<bool> fixed;
    std::vector<double> state{}; // flattened state after imposing prescribed traces
};
// Reassemble the stationary equations at an arbitrary comparison state.
// Prescribed values are enforced before assembly. Their residual rows
// are zero and their tangent rows/columns reduce to an identity block.
// Emit entries in flattened real-coordinate order and sum duplicates.
StationaryLinearization linearizeHigher(const Model&,const SystemStudy&,
                                       const Discretization&,
                                       const std::vector<std::vector<double>>& values,
                                       const EmitEntry&,const Check& check={});
} // namespace penta::mp
