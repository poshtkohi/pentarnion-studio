#pragma once
#include "fem_tetra_layout.hpp"
#include "fem_tetra_certified_api.h"

namespace penta::fem::detail {

inline bool tetraCertifiedLayout(const penta_fem_tetra_adaptive_request_v1& request,VolumeLayout& out,bool lifted=false) {
    const auto& initial=request.tetra;
    if(!tetraLayout(initial,out)||initial.base.order<2||request.max_refinements>8||
       request.max_elements<initial.element_count||request.max_elements>4096)return false;
    out.elements=request.max_elements;
    out.vertices=initial.vertex_count+out.elements-initial.element_count;
    const auto edgeAndFaceDofs=initial.base.order==2?6u:16u;
    out.dofs=out.vertices+edgeAndFaceDofs*out.elements;
    // The rational certificate scratch allocation is reused for each cell.
    // Mesh/degree maps, assembly, both meshes and retained arrays scale with the cap.
    out.bytes=4*1024*1024+out.vertices*448+out.dofs*240+out.elements*(4096+40*out.local*out.local);
    if(lifted)out.bytes+=2*sizeof(double)*out.dofs;
    return true;
}

} // namespace penta::fem::detail
