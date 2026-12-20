#include "penta/fluid_structure.hpp"
#include "penta/interfaces.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
std::vector<Point> projectFluidLoad(const Component& fluid,std::string from,
    std::span<const Point> forces,const Component& solid,std::string to,int order,const Check& check) {
    const int d=fluid.mesh.dimension;
    if (d!=solid.mesh.dimension || forces.size()!=fluid.mesh.boundary.size() || from.empty() || to.empty())
        throw std::invalid_argument("Check flow and solid dimensions, boundary forces and interface names.");
    auto source=buildSpace(fluid,domainSupport(fluid,Entity::Boundary,from,check),1,check);
    auto target=buildSpace(solid,domainSupport(solid,Entity::Boundary,to,check),order,check);
    auto volume=buildSpace(solid,domainSupport(solid,Entity::Region,"",check),order,check);
    if (!(source.measure>0) || std::abs(source.measure-target.measure)>1.e-7*source.measure)
        throw std::invalid_argument("Fluid and solid interface area must agree, including planar thickness.");
    const auto& rule=quadrature(d-1,5);
    if (double(source.elements.size())*target.elements.size()*rule.size()>5.e7)
        throw std::length_error("Fluid load projection exceeds the interface search budget.");
    // All selected surface points must lie on the opposing patch. Testing
    // both directions prevents an accidentally uncovered or disjoint tip.
    for (const auto& x:target.points) locate(source,x,check);
    for (const auto& x:source.points) locate(target,x,check);
    std::vector<std::size_t> ids(target.points.size());
    for (std::size_t i=0;i<target.domain.vertices.size();++i) ids[i]=volume.domain.local.at(target.domain.vertices[i]);
    for (auto [edge,id]:target.edges) ids[id]=volume.edges.at(edge);
    std::vector<Point> load(volume.points.size());
    for (std::size_t i=0;i<source.elements.size();++i) {
        if (check) check();
        const auto& el=source.elements[i];
        const auto& f=forces[source.domain.elements.at(i).parent];
        for (int j=0;j<3;++j) if (!std::isfinite(f[j]) || (j>=d && f[j]!=0))
            throw std::invalid_argument("Invalid interface force.");
        double area=0;
        for (auto& q:rule) area+=q.weight*evaluateSpace(el,q.bary).measure;
        if (!(area>0)) throw std::invalid_argument("Degenerate fluid face.");
        for (auto& q:rule) {
            const auto p=evaluateSpace(el,q.bary);
            auto [e,b]=locate(target,p.point,check);
            const auto& other=target.elements.at(e);
            auto shape=evaluateSpace(other,b);
            for (int k=0;k<other.count;++k) {
                auto& v=load.at(ids.at(other.nodes[k]));
                for (int j=0;j<d;++j) v[j]+=shape.values[k]*p.measure*q.weight/area*f[j];
            }
        }
    }
    return load;
}
} // namespace penta::mp
