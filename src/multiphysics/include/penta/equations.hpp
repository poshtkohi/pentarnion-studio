#pragma once
#include "coupled.hpp"

namespace penta::mp {
struct SystemStudy {
    std::string component;
    std::vector<std::string> fields; // field order, then each field's basis order
    NonlinearOptions options;
    Limits limits;
};
// Compile immutable laws on one conforming mesh. Returned problems own all
// data, including derivative programs. No callbacks into a script interpreter.
SystemProblem compileSystem(const Model&,const SystemStudy&,const Check& check={});
std::string sourceUnit(const Field&);
std::string fluxUnit(const Field&);
bool needsSystem(const Component&,const Field&);
} // namespace penta::mp
