#include "constitutive_detail.hpp"
#include <cmath>

namespace penta::mp {
StressInvariants invariants(const Tensor& stress) {
    StressInvariants r;
    mechanics::principalSystem(stress,r.principal,r.directions);
    const auto& s=r.principal;
    r.hydrostatic=-(s[0]/3+s[1]/3+s[2]/3);
    r.maxShear=0.5*(s[0]-s[2]);
    r.vonMises=std::hypot(s[0]-s[1],s[1]-s[2],s[2]-s[0])/std::sqrt(2.);
    return r;
}
} // namespace penta::mp
