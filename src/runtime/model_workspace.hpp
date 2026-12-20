#pragma once
#include "interpreter.hpp"

namespace penta::runtime {
// Only valid during the visitor. The adapter can read typed data without
// retaining interpreter objects or parsing the console representation.
struct ModelWorkspace {
    struct Table {
        std::size_t rows=0, columns=0;
        std::vector<double> data;
        double at(std::size_t r,std::size_t c=0) const {return data.at(r*columns+c);}
    };
    std::function<Table(std::string_view)> table;
    std::function<std::string(std::string_view)> text;
    std::function<std::vector<std::string>(std::string_view)> keys;
};
ExecutionResult executeModel(std::string_view source,const language::AnalysisOptions&,
    const ExecutionOptions&,const std::function<void(const ModelWorkspace&)>& inspect);
}
