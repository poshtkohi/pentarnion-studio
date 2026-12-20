#include "penta/deformation.hpp"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace penta::mp {
MechanicsFields deriveFields(std::span<const Tensor> stress,std::span<const Tensor> strain,const Check& check) {
    if(stress.size()!=strain.size()) throw std::invalid_argument("Stress and strain rows differ.");
    MechanicsFields result;
    for(std::size_t row=0;row<stress.size();++row) {
        if(check && !(row%256)) check();
        for(int j:{0,4,8,1,5,2}) {
            result.stress.push_back(stress[row][j]);
            result.strain.push_back(strain[row][j]);
        }
        const auto s=invariants(stress[row]),e=invariants(strain[row]);
        for(int k=0;k<3;++k) {
            result.principalStress.push_back(s.principal[k]);
            result.principalStrain.push_back(e.principal[k]);
            for(int i=0;i<3;++i) result.directions.push_back(s.directions[3*i+k]);
        }
        result.mises.push_back(s.vonMises);
        result.shear.push_back(s.maxShear);
        result.hydrostatic.push_back(s.hydrostatic);
        result.dilatation.push_back(strain[row][0]+strain[row][4]+strain[row][8]);
    }
    return result;
}

Point supportForce(const Space& s,const Domain& side,std::span<const Point> reactions) {
    if(side.location!=Entity::Boundary || side.dimension!=s.domain.dimension || reactions.size()!=s.points.size())
        throw std::invalid_argument("Expected a matching boundary and nodal reaction table.");
    std::set<std::size_t> nodes;
    for(const auto& e:side.elements) for(int j=0;j<side.corners;++j) {
        const auto a=side.vertices.at(e.cell.nodes[j]);
        nodes.insert(s.domain.local.at(a));
        for(int k=0;k<j;++k) {
            const auto b=side.vertices.at(e.cell.nodes[k]);
            auto it=s.edges.find({std::min(a,b),std::max(a,b)});
            if(it!=s.edges.end()) nodes.insert(it->second);
        }
    }
    Point total{};
    for(auto j:nodes) {
        if(j>=reactions.size()) throw std::invalid_argument("Boundary node outside solid.");
        for(int k=0;k<3;++k) total[k]+=reactions[j][k];
    }
    return total;
}
} // namespace penta::mp
