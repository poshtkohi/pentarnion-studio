#pragma once

#include "fem_tetra_layout.hpp"
#include "fem_tetra_adaptive_api.h"

namespace penta::fem::detail {

inline bool tetraAdaptiveLayout(const penta_fem_tetra_adaptive_request_v1& request,VolumeLayout& out) {
    const auto& initial=request.tetra;
    if(!tetraLayout(initial,out)||initial.base.order!=1||request.max_refinements>8||
       request.max_elements<initial.element_count||request.max_elements>16384)return false;
    out.elements=request.max_elements;
    // Every new edge midpoint contributes at least one extra tetrahedron.
    out.vertices=initial.vertex_count+(out.elements-initial.element_count);
    out.dofs=out.vertices;
    // Account for one assembled level, plus retained mesh arrays and a trial
    // refinement with selected-edge incidence lists.
    out.bytes=65536+out.vertices*448+out.elements*(4096+40*out.local*out.local);
    return true;
}

} // namespace penta::fem::detail
