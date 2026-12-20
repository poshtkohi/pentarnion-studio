// Plane stress patch in a standalone C++20 host. No Studio or Qt types.
#include <penta/mechanics.hpp>
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component block;
    block.name="square";
    block.mesh={2,{{0,0},{1,0},{1,1},{0,1}},{{{0,1,2}},{{0,2,3}}},
                    {{{0,3},1},{{0,1},2},{{1,2},3},{{2,3},4}},{},{}};
    block.selections={{"left",Entity::Boundary,{1},{}},{"base",Entity::Boundary,{2},{}},
                      {"right",Entity::Boundary,{3},{}}};
    SolidStudy s;
    s.mode="plane_stress";
    ElasticMaterial metal;
    metal.young=2e9; metal.poisson=0.3;
    s.regions={{"",metal}};
    s.boundaries={{"left","roller",{},0},{"base","roller",{},1},{"right","traction",{2e6,0}}};
    auto result=solveSolid(block,s);
    std::cout << "Horizontal reaction (N) " << result.reaction[0] << '\n';
    for(std::size_t i=0;i<result.displacement.size();++i) {
        auto x=result.space.points[i],u=result.displacement[i];
        if(std::hypot(u[0]-.001*x[0],u[1]+.0003*x[1])>1e-10) return 1;
    }
    return std::abs(result.reaction[0]+2e6)<1e-4 ? 0 : 1;
}
