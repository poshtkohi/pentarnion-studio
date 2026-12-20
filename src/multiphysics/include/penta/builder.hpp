#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace penta::mp::builder {
// Version 1 declarative model. Names are case sensitive. Operands and
// option values are Studio expressions, with quoted strings kept quoted.
// For a plain expression set call empty and place the expression in args[0].
// For an action leave type and name empty. For assignment leave type empty.
struct Step {
    std::string type, name, call;
    std::vector<std::string> args;
    std::vector<std::pair<std::string,std::string>> options;
    std::string comment; // preceding % lines, including their markers
    bool operator==(const Step&) const = default;
};
struct Model {
    std::vector<Step> steps;
    std::string trailingComment;
    bool operator==(const Model&) const = default;
};

// Parsing and generation never execute code. Both reject unsupported
// statements via std::invalid_argument. Studio's checker is still required
// for names, types and physics. Generated steps end in a semicolon.
Model parse(std::string_view source);
std::string source(const Model&);
// Presentation only, without comments or full-model validation. Hosts must
// use source(model) for a checked script before running or saving a draft.
std::string statement(const Step&);
} // namespace penta::mp::builder
