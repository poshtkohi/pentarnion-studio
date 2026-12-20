#pragma once
#include "penta/builder.hpp"
#include "penta/scene.hpp"
#include <string_view>

namespace penta::mp::preview {
// No interpreter, GUI or CAD kernel dependencies. The host supplies a
// constructor signature (r real, s shape, p point table, t file) and
// evaluates the resulting ordered operations with its geometry engine.
using Signature = std::function<std::string_view(std::string_view)>;
struct Material {
    std::string name, region;
    std::optional<std::array<double,6>> box;
};
struct Operation {
    std::string name, call, file;
    std::size_t step = 0;
    std::vector<double> numbers, points;
    std::size_t columns = 0;
    std::vector<std::size_t> inputs;
    bool visible = true;
    std::vector<Material> materials;
};
struct Plan {
    std::vector<Operation> operations;
    std::vector<std::string> notes;
};
// stop is an inclusive source step for inspecting construction history.
Plan plan(const builder::Model&, const Signature&, std::size_t stop=scene::noIndex,
          const scene::Check& check={});

struct Display {
    std::vector<scene::Body> bodies;
    std::vector<std::size_t> steps; // source step for each body
    std::vector<std::string> notes;
};
// Parts are local CAD identifiers, never finite-element region tags.
// Empty parts denotes one body. Box colours require full containment.
void append(Display&,const Operation&,scene::Body,std::span<const int> parts);
} // namespace penta::mp::preview
