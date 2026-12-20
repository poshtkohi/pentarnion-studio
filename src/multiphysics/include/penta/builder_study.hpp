#pragma once
#include "penta/builder_catalog.hpp"
#include "penta/scene.hpp"
namespace penta::mp::builder {
// Inspector contract for hosts without a Studio runtime. Matrix storage is
// row-major, with one-based connectivity. Missing paths give empty results.
struct Table {
    std::size_t rows=0, columns=0;
    std::vector<double> data;
    double at(std::size_t r,std::size_t c=0) const;
};
struct Reader {
    std::function<Table(std::string_view)> table;
    std::function<std::string(std::string_view)> text;
    std::function<std::vector<std::string>(std::string_view)> keys;
};
struct Request {
    Model program;
    std::string grid,solution;
};
struct Study {
    scene::Mesh mesh;
    std::vector<scene::Field> fields;
    std::vector<std::string> notes;
};
// By default stop at the last solve. Include subsequent checks and plots on request.
Request prepare(const Model&,bool meshOnly,bool includeChecks=false);
Study inspect(const Request&,const Reader&);
void refine(Step& mesh,const scene::Pick&,double elementSize);
Step selection(const Model& prefix,const scene::Pick&);
} // namespace penta::mp::builder
