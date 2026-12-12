#pragma once

#include "fem_volume_layout.hpp"
#include "fem_tetra_api.h"

namespace penta::fem::detail {

inline bool tetraLayout(const penta_fem_tetra_request_v1& request,VolumeLayout& out) {
    const auto p=request.base.order;
    const auto e=request.element_count;
    const auto v=request.vertex_count;
    if(p<1||p>3||e<1||e>16384||v<4||v>4*e||request.boundary_count>4*e||
       request.dirichlet_count>4*e||request.neumann_count>4*e)return false;
    out.vertices=v;
    out.elements=e;
    out.local=(p+1)*(p+2)*(p+3)/6;
    const auto dofBound=v+6*e*(p-1)+(p==3?4*e:0);
    out.dofs=dofBound<100000?dofBound:100000;
    out.bytes=65536+v*256+out.dofs*144+e*(3072+40*out.local*out.local);
    return true;
}

} // namespace penta::fem::detail
