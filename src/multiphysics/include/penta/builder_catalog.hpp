#pragma once
#include "penta/builder.hpp"

namespace penta::mp::builder {
// All values use Studio source notation, including quoted strings.
// Pass the statements BEFORE the insertion point as the context.
struct Preset { std::string id, group, title; };
const std::vector<Preset>& presets();
Step preset(std::string_view id, const Model& context);
std::string title(const Step&);
std::string group(const Step&);
std::string guidance(const Step&);

// A property is a suggestion for the editor. The checker and solver
// remain authoritative, including for expressions entered by hand.
struct Property {
    std::string key, label, initial;
    std::vector<std::string> choices;
};
std::vector<Property> arguments(const Step&, const Model&);
std::vector<Property> settings(const Step&, const Model&);
} // namespace penta::mp::builder
