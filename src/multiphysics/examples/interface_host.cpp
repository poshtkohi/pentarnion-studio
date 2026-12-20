// A two-layer strip, 2 m long with a 1 m^2 cross-section. The layers
// share geometric vertices but have separate unknowns on their joint.
#include <penta/interfaces.hpp>
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component c;
    c.name="strip";
    c.mesh={2,{{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}},
            {{{0,1,4},1},{{0,4,3},1},{{1,2,5},2},{{1,5,4},2}},
            {{{0,3},1},{{2,5},2},{{0,1},3},{{1,2},3},{{3,4},3},{{4,5},3}},
            {{{4,1},4}}};
    c.selections={{"left",Entity::Region,{1}},{"right",Entity::Region,{2}},
                  {"hot",Entity::Boundary,{1}},{"cold",Entity::Boundary,{2}},
                  {"joint",Entity::Interface,{4}}};
    const Property k{"conductivity",{{2},"W/(m*K)"}};
    c.materials={{"one","left",{k}},{"two","right",{k}}};
    Field a{"Ta","heat","K"}, b{"Tb","heat","K"};
    a.selection="left"; b.selection="right";
    c.fields={a,b};
    c.conditions={{"Ta","hot","fixed",{{330},"K"}},{"Tb","cold","fixed",{{290},"K"}}};
    c.parameters={{"hjoint",1,"W/(m^2*K)"}};
    c.transfers={{"joint","Ta","Tb","hjoint*(Ta-Tb)","W/m^2"}};
    const auto result=solveDomains({"layers",{c}},{"strip",{"Ta","Tb"}});
    const auto left=domainSupport(c,Entity::Region,"left");
    const auto right=domainSupport(c,Entity::Region,"right");
    const auto joint=domainSupport(c,Entity::Interface,"joint");
    const auto& hot=result.final.fields.at(0);
    const auto& cold=result.final.fields.at(1);
    const auto drop=jump(left,right,joint,hot.values,cold.values);
    const auto heat=outwardFlux(left,joint,hot.flux);
    std::cout<<"Heat "<<heat<<" W, interface jump "<<drop.at(0)<<" K\n";
    return std::abs(heat-20)<1.e-9 && std::abs(drop.at(0)-20)<1.e-9 &&
           std::abs(average(left,hot.values)-325)<1.e-9 &&
           std::abs(average(right,cold.values)-295)<1.e-9 ? 0 : 1;
}
