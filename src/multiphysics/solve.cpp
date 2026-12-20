#include "penta/mp.hpp"
#include <stdexcept>
#include <utility>

namespace penta::mp {
std::vector<Solution> solve(const Model& model,const Study& study,const Check& check) {
    std::vector<Solution> results;
    Study current=study;
    // Compile coordinate zero first to validate the entire model, including
    // uniqueness and field width. All coordinates share the same topology.
    std::size_t width=1;
    for (std::size_t i=0; i<width; ++i) {
        if (check) check();
        auto problem=compile(model,current,i,check);
        if (i==0) {
            for (const auto& c:model.components) if (c.name==study.component)
                for (const auto& f:c.fields) if (f.name==study.field) width=f.width;
            if (problem.mesh.vertices.size()>study.limits.maxDofs/width)
                throw std::length_error("Combined field width exceeds the study DOF limit.");
        }
        auto result=solveStationary(problem,check);
        if (result.values.size()>study.limits.maxDofs/width)
            throw std::length_error("Combined field width including contact exceeds the study DOF limit.");
        auto reserve=[&](std::size_t n,std::size_t bytes) {
            if (n>current.limits.maxBytes/bytes)
                throw std::length_error("Combined field outputs exceed the study memory limit.");
            current.limits.maxBytes-=n*bytes;
        };
        reserve(result.points.size(),sizeof(Point)+2*sizeof(double));
        reserve(result.cells.size(),sizeof(Cell)+sizeof(Point)+sizeof(double));
        results.emplace_back(std::move(result));
    }
    return results;
}
} // namespace penta::mp
