#pragma once
#include "penta/equations.hpp"
#include "penta/transient.hpp"

namespace penta::mp::detail {
// A timed point program has a passive time input. The optional material
// map keeps capacity assignment identical to the stationary cell labels.
SystemProblem compileVolume(const Model&,const SystemStudy&,const Check&,
                            TimedPointLaw*,std::vector<std::size_t>*);
}
