#pragma once

#include "language/frontend.hpp"

#include <nlohmann/json.hpp>
#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace penta::runtime::detail {
struct SymbolicData {
    language::Type type=language::Type::Symbolic;
    std::vector<std::string> entries;
    std::map<std::string,std::string> names;
    nlohmann::json conditions=nlohmann::json::array();
    nlohmann::json metadata=nlohmann::json::object();
    algebra::universal::DefinitionPtr algebra;
    std::string gamma;
    std::size_t rows=1, columns=1;
    bool complex=false, approximate=false;
};
using SymbolicValue=std::shared_ptr<const SymbolicData>;
}
