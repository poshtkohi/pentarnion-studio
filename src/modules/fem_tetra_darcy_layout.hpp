#pragma once
#include "fem_tetra_layout.hpp"
#include "fem_tetra_darcy_api.h"
#include <algorithm>

namespace penta::fem::detail {
inline bool tetraDarcyLayout(const penta_fem_tetra_request_v1& request,VolumeLayout& layout) {
    if(!tetraLayout(request,layout)||request.base.order!=1||layout.elements>64)return false;
    layout.dofs=std::max(layout.dofs,layout.elements);
    const auto worst=5*layout.elements;
    layout.bytes+=2*sizeof(double)*worst*worst+128*worst;
    return true;
}
}
