#pragma once
#include "fsi.hpp"

namespace penta::mp {
// The saved frame occupies row zero. Supply its time, reference P2 mesh
// displacement, flow velocity and pressure. FSI additionally requires
// solid displacement, velocity and acceleration. For BDF2 pass the prior
// frame as older (nullptr only if restarting at the initial instant).
// Other output fields of row zero are copied as supplied.
AleFlowResult solveAleFlowFrom(const Component&,const AleFlowPlan&,const AleFlowFrame& restart,
                               const AleFlowFrame* older=nullptr,const Check& check={});
FsiResult solveFsiFrom(const Component&,const Component&,const FsiPlan&,const FsiFrame& restart,
                       const Check& check={});
} // namespace penta::mp
