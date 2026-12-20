#pragma once
#include "mp.hpp"
#include <map>

namespace penta::mp {

// A physics declaration describes a scalar unknown and its governing terms.
// The name is also the symbol used in other fields' laws and couplings.
// Formula strings use SI quantities. capacity is a numeric string, with
// optional capacity_unit. All values are copied into the component on success.
struct Physics {
    std::string kind, name;
    std::map<std::string,std::string> options{};
};

// Lower into ordinary Field and Equation values, without a solver or host
// dependency. Fields may reference other unknowns declared later. Assembly
// binds those names, resolves mesh selections and checks material coverage.
// An invalid declaration leaves the component's model data unchanged.
void addPhysics(Component& component,const Physics& declaration);

} // namespace penta::mp
