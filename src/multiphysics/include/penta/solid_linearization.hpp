#pragma once
#include "mechanics.hpp"

namespace penta::mp {
// Only free directions participate in the displacement block. state[j]
// multiplies directions[j].axis at node directions[j].node. The P1 pressure
// coordinates follow the displacement block in Space::domain.points order.
struct SolidDirection {
    std::size_t node;
    Point axis;
};
struct SolidLinearization {
    Space space;
    std::vector<Point> displacement; // projected to satisfy the prescribed traces
    std::vector<SolidDirection> directions;
    std::vector<double> state,residual;
    // Candidate pressure pins in state order. Gauge equations have NOT been
    // inserted. A coupled host can instead impose a zero mean or a datum.
    std::vector<std::size_t> gauges;
};
using EmitSolidEntry=std::function<void(std::size_t row,std::size_t column,double value)>;
// Weighted d residual[row] / d freeStrain(cell,bary). The host multiplies
// this by e.g. alpha[cell]*temperature_basis[j](bary) and sums over points.
// Cell index is the original mesh row. Position is in reference metres.
using EmitExpansionEntry=std::function<void(std::size_t row,std::size_t cell,const Bary& bary,
                                            const Point& position,double value)>;
// Assemble the original stationary residual and exact material tangent at
// full load. Pass empty spans for zero initial data. Nonempty spans are in
// Space::points and Space::domain.points order. All indices are zero-based.
SolidLinearization linearizeSolid(const Component&,const SolidStudy&,
    std::span<const Point> displacement,std::span<const double> pressure,
    const EmitSolidEntry& tangent,const EmitExpansionEntry& expansion={},const Check& check={});
} // namespace penta::mp
