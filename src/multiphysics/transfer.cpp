#include "penta/transfer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id = std::size_t;
void require(bool ok) {
    if (!ok) throw std::invalid_argument("Incompatible P1 refinement or field support.");
}
void poll(const Check& check,Id i) {
    if (check && i%512==0) check();
}
void validate(const Domain& d,const Check& check) {
    require((d.dimension==2 || d.dimension==3) &&
            (d.location==Entity::Region || d.location==Entity::Boundary || d.location==Entity::Interface) &&
            d.corners==d.dimension+(d.location==Entity::Region?1:0) &&
            d.vertices.size()==d.points.size() && !d.elements.empty());
    for (Id i=0;i<d.vertices.size();++i) {
        poll(check,i);
        require(d.vertices[i]<d.local.size() && d.local[d.vertices[i]]==i);
    }
    for (Id i=0;i<d.elements.size();++i) {
        poll(check,i);
        const auto& e=d.elements[i];
        require(e.parent<d.elementOf.size() && d.elementOf[e.parent]==i &&
                std::isfinite(e.measure) && e.measure>0);
        for (int k=0;k<d.corners;++k) require(e.cell.nodes[k]<d.vertices.size());
    }
}
} // namespace

std::vector<double> transferP1(const Refinement& r,const Domain& coarse,const Domain& fine,
                               std::span<const double> values,const Check& check) {
    if (check) check();
    validate(coarse,check);
    validate(fine,check);
    require(coarse.dimension==fine.dimension && fine.dimension==r.mesh.dimension &&
            coarse.location==fine.location && coarse.thickness==fine.thickness &&
            coarse.vertices.size()==values.size() && fine.local.size()==r.parents.size() &&
            r.parents.size()==r.mesh.vertices.size());

    // Check physical positions in the domains' common unit. The parent
    // table may have been generated before conversion to SI.
    for (Id i=0;i<values.size();++i) {
        poll(check,i);
        if (!std::isfinite(values[i])) throw std::invalid_argument("Nonfinite P1 coordinate.");
    }
    std::vector<double> result(fine.points.size());
    for (Id i=0;i<fine.vertices.size();++i) {
        poll(check,i);
        const auto [u,v]=r.parents[fine.vertices[i]];
        require(u<coarse.local.size() && v<coarse.local.size());
        const auto a=coarse.local[u], b=coarse.local[v];
        require(a<values.size() && b<values.size() && coarse.vertices[a]==u && coarse.vertices[b]==v);
        for (Id j=0;j<3;++j) {
            const double x=coarse.points[a][j], y=coarse.points[b][j];
            require(std::isfinite(x) && std::isfinite(y) &&
                    std::abs(fine.points[i][j]-std::midpoint(x,y))<=
                    32*std::numeric_limits<double>::epsilon()*std::max(std::abs(x),std::abs(y)));
        }
        result[i]=std::midpoint(values[a],values[b]);
    }

    // Verify conservation of *each* parent shape function. Its integral
    // is parent.measure / corners. Every child vertex contributes half
    // its lumped weight to each endpoint, twice to a retained vertex.
    // This checks coverage even when the input field vanishes or changes
    // sign. The common divisor "corners" cancels on both sides.
    const auto& parents=fine.location==Entity::Region?r.cellParents:
        fine.location==Entity::Boundary?r.boundaryParents:r.interfaceParents;
    require(parents.size()==fine.elementOf.size());
    std::vector<std::array<long double,4>> weights(coarse.elements.size());
    for (Id i=0;i<parents.size();++i) {
        poll(check,i);
        require(parents[i]<coarse.elementOf.size());
        const auto p=coarse.elementOf[parents[i]], q=fine.elementOf[i];
        require((p==noDomainIndex)==(q==noDomainIndex));
        if (p==noDomainIndex) continue;
        require(p<coarse.elements.size() && q<fine.elements.size());
        const auto& original=coarse.elements[p];
        const auto& child=fine.elements[q];
        require(original.parent==parents[i] && child.parent==i);
        for (int j=0;j<fine.corners;++j) {
            const auto vertex=fine.vertices[child.cell.nodes[j]];
            for (const auto end:r.parents[vertex]) {
                int k=0;
                while (k<coarse.corners && coarse.vertices[original.cell.nodes[k]]!=end) ++k;
                require(k<coarse.corners);
                weights[p][k]+=0.5L*child.measure;
            }
        }
    }
    for (Id i=0;i<weights.size();++i) {
        poll(check,i);
        const auto expected=coarse.elements[i].measure;
        for (int k=0;k<coarse.corners;++k)
            if (std::abs(weights[i][k]-expected)>2e-10L*expected)
                throw std::invalid_argument("Refined mesh does not conserve parent P1 integrals.");
    }
    if (check) check();
    return result;
}

} // namespace penta::mp
