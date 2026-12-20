#pragma once

#include "penta/builder.hpp"
#include "penta/gizmo.hpp"

namespace penta::mp::gizmo {
// Apply one gesture to the source step that owns the selected body.
// All parts of the same step move together. The returned index selects
// the transformed shape, even if the original was inline in cadmesh.
// Store a single undo snapshot when the model changes. An invalid edit
// throws std::invalid_argument and leaves the input untouched.
std::size_t commit(builder::Model& model, std::size_t step, const Transform& transform);

struct Placement {
    Point position{},axis{0,0,1};
    double angle=0,factor=1; // radians, cumulative positive uniform scale
    bool planar=false;
};
struct BodyGroup {
    std::size_t first=0,last=0; // inclusive source indices
    Placement placement;
};

// Use the literal centre, base centre or lower corner of a primitive.
// Otherwise track the image of the world origin under the generated
// transforms. No parameter expression is evaluated or replaced.
bool usesOrigin(const builder::Step& base);

// Return groups in source order. Only exclusive, contiguous, numeric
// gizmo operations are folded. Other shape steps remain individual rows.
std::vector<BodyGroup> bodyGroups(const builder::Model&);

// Apply an absolute placement as one atomic edit about the reference
// point. Return the new last step. Re-read the groups after any edit.
std::size_t setPlacement(builder::Model&,const BodyGroup&,const Placement&);
} // namespace penta::mp::gizmo
