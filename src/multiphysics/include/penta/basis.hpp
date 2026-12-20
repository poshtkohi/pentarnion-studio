#pragma once
#include "mp.hpp"
namespace penta::mp {
using Bary=std::array<double,4>;
// Local basis functions ordered by vertex, then lexicographic edge.
// The gradients supplied for the barycentric coordinates may already
// include a map to physical space, including tangential gradients.
struct Basis {
    std::array<double,10> values{};
    std::array<Point,10> gradients{};
};
Basis lagrange(int dim,int order,const Bary&,const std::array<Point,4>&);
} // namespace penta::mp
