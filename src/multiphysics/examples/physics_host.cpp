// Three 1 m conducting layers with 1 m^2 cross-section. A single
// temperature field spans the two electrical contacts and both sinks.
#include <penta/interfaces.hpp>
#include <penta/physics.hpp>
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component bar;
    bar.name="bar";
    bar.mesh={2,{{0,0},{1,0},{2,0},{3,0},{0,1},{1,1},{2,1},{3,1}},
              {{{0,1,5},1},{{0,5,4},1},{{1,2,6},2},{{1,6,5},2},{{2,3,7},3},{{2,7,6},3}},
              {{{0,4},1},{{3,7},2},{{0,1},3},{{1,2},3},{{2,3},3},{{4,5},3},{{5,6},3},{{6,7},3}},
              {{{1,5},1},{{2,6},2}}};
    bar.selections={{"left",Entity::Region,{1},{}},{"centre",Entity::Region,{2},{}},
                    {"right",Entity::Region,{3},{}},{"lead",Entity::Boundary,{1},{}},
                    {"ground",Entity::Boundary,{2},{}},{"first",Entity::Interface,{1},{}},
                    {"second",Entity::Interface,{2},{}}};
    bar.materials={{"a","left",{}},{"b","centre",{}},{"c","right",{}}};

    addPhysics(bar,{"electric_currents","Va",{{"selection","left"},{"conductivity","2"}}});
    addPhysics(bar,{"electric_currents","Vb",{{"selection","centre"},{"conductivity","1"}}});
    addPhysics(bar,{"electric_currents","Vc",{{"selection","right"},{"conductivity","4"}}});
    addPhysics(bar,{"heat_transfer","T",{{"conductivity","1"},{"initial","300"}}});
    bar.conditions={{"Va","lead","fixed",{{5},"V"},{},{}},
                    {"Vc","ground","fixed",{{0},"V"},{},{}},
                    {"T","lead","fixed",{{300},"K"},{},{}},
                    {"T","ground","fixed",{{300},"K"},{},{}}};
    bar.transfers={{"first","Va","Vb","4*(Va-Vb)","A/m^2"},
                   {"second","Vb","Vc","2*(Vb-Vc)","A/m^2"}};
    bar.couplings={{"joule_heating","Va","T"},{"joule_heating","Vb","T"},
                   {"joule_heating","Vc","T"}};

    const auto result=solveDomains({"Resistive contacts",{bar}},{"bar",{"Va","Vb","Vc","T"},{},{}});
    const auto& electric=result.final.fields.at(0);
    const auto& heat=result.final.fields.at(3);
    const auto left=domainSupport(bar,Entity::Region,"left");
    const auto first=domainSupport(bar,Entity::Interface,"first");
    const double current=outwardFlux(left,first,electric.flux);

    // Prescribed reactions are positive inwards. The heat sinks remove
    // 31/6 W and 29/6 W, as found by integrating the axial heat balance.
    double sinkLeft=0,sinkRight=0;
    for (std::size_t i=0;i<heat.points.size();++i) {
        if (heat.points[i][0]==0) sinkLeft-=heat.reactions.at(i);
        if (heat.points[i][0]==3) sinkRight-=heat.reactions.at(i);
    }
    const double watts=heat.jouleBulk+heat.jouleContact;
    std::cout<<"Current "<<current<<" A, bulk "<<heat.jouleBulk<<" W, contacts "
             <<heat.jouleContact<<" W, total "<<watts<<" W\n"
             <<"Heat removed at left and right ends: "<<sinkLeft<<" W, "<<sinkRight<<" W\n";
    const auto near=[](double x,double y){return std::abs(x-y)<1.e-8;};
    return near(current,2) && near(heat.jouleBulk,7) && near(heat.jouleContact,3) &&
           near(watts,5*current) && near(sinkLeft,31./6) && near(sinkRight,29./6) &&
           near(heat.balance,0) ? 0 : 1;
}
