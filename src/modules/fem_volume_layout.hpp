#pragma once

#include "fem_volume_api.h"

namespace penta::fem::detail {

struct VolumeLayout {
    uint64_t dofs=1,vertices=1,elements=1,local=0,bytes=0;
};

inline bool volumeLayout(const penta_fem_volume_request_v1& request,VolumeLayout& out) {
    if(request.order<1||request.order>3)return false;
    out=VolumeLayout{};
    const auto p=request.order;
    for(const auto subdivisions:request.subdivisions) {
        if(!subdivisions||subdivisions>64)return false;
        out.vertices*=subdivisions+1;
        out.elements*=subdivisions;
        out.dofs*=p*subdivisions+1;
    }
    if(out.elements>16'384||out.dofs>100'000)return false;
    out.local=(p+1)*(p+1)*(p+1);
    out.bytes=65536+out.vertices*160+out.dofs*144+
        out.elements*(640+40*out.local*out.local);
    return true;
}

} // namespace penta::fem::detail
