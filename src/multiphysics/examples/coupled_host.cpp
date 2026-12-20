// A two-layer conductor. This executable has no CAD, scripting or GUI dependency.
#include <penta/equations.hpp>
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component c;
    c.name="strip";
    c.mesh={2, {{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}},
        {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
        {{{0,1},1},{{1,2},1},{{2,5},2},{{5,4},1},{{4,3},1},{{3,0},3}},
        {{{1,4},4}}};
    c.selections={{"a",Entity::Region,{1}},{"b",Entity::Region,{2}},
                  {"left",Entity::Boundary,{3}},{"right",Entity::Boundary,{2}}};
    const Property k{"thermal_conductivity",{{1},"W/(m*K)"}};
    c.materials={{"first","a",{k,{"electrical_conductivity",{{1},"S/m"}}}},
                 {"second","b",{k,{"electrical_conductivity",{{2},"S/m"}}}}};
    c.fields={{"V","electric","V"},{"T","heat","K"}};
    c.fields[1].initial={300};
    c.conditions={{"V","left","fixed",{{3},"V"}},{"V","right","fixed",{{0},"V"}},
                  {"T","left","fixed",{{300},"K"}},{"T","right","fixed",{{300},"K"}}};
    c.couplings={{"joule_heating","V","T"}};
    SystemStudy study{"strip",{"V","T"}};
    study.options.coupling=Coupling::OneWay;
    // The compiled problem outlives the temporary source model.
    const auto problem=compileSystem({"two layers",{c}},study);
    const auto result=solveCoupled(problem);
    const auto& r=result.fields[0].reactions;
    const double watts=3*(r[0]+r[3]);
    std::cout<<"Input "<<watts<<" W, total heat "<<result.integrals[1]
             <<" W, layer densities "<<result.sources[1][0]<<" and "<<result.sources[1][2]<<" W/m^3\n";
    return std::abs(watts-6)<1e-9 && std::abs(watts-result.integrals[1])<1e-9
        && std::abs(result.sources[1][0]-4)<1e-9 && std::abs(result.sources[1][2]-2)<1e-9 ? 0:1;
}
