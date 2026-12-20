// A host supplies coordinates, connectivity and tags without a CAD kernel or Studio.
#include <penta/mp.hpp>
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component c;
    c.name="strip";
    c.lengthUnit="mm";
    c.thickness={{1},"mm"};
    c.mesh={2, {{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}},
        {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
        {{{0,1},1},{{1,2},1},{{2,5},2},{{5,4},1},{{4,3},1},{{3,0},3}},
        {{{1,4},4}}};
    c.selections={{"a",Entity::Region,{1}},{"b",Entity::Region,{2}},
                  {"hot",Entity::Boundary,{3}},{"cold",Entity::Boundary,{2}}};
    c.materials={{"first","a",{{"conductivity",{{2},"W/(m*K)"}}}},
                 {"second","b",{{"conductivity",{{4},"W/(m*K)"}}}}};
    c.fields={{"T","heat","K"}};
    c.conditions={{"T","hot","fixed",{{350},"K"}},{"T","cold","fixed",{{290},"K"}}};
    const Model model{"two layers",{c}};
    const auto results=solve(model,{"strip","T"});
    const auto& s=results.at(0);
    std::cout<<"Interface "<<s.values.at(1)<<" K, flux "<<s.flux.at(0)[0]<<" W/m^2\n";
    return std::abs(s.values.at(1)-310)<1e-8 && std::abs(s.flux.at(0)[0]-80000)<1e-5
        && std::abs(s.balance)<1e-10 ? 0:1;
}
