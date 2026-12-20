// Independent C++20 host. Run a space-charge capacitor and an adjoint
// study of its mean without the Studio runtime or a CAD installation.
#include "penta/adaptation.hpp"
#include "penta/physics.hpp"
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component slab;
    slab.name="gap";
    slab.mesh={2,{{0,0},{1,0},{1,1},{0,1}},
        {{{0,1,2},1},{{0,2,3},1}},
        {{{0,3},1},{{1,2},2},{{0,1},3},{{2,3},3}},{}};
    slab.selections={{"bulk",Entity::Region,{1},{}},{"anode",Entity::Boundary,{1},{}},
                     {"cathode",Entity::Boundary,{2},{}}};
    slab.materials={{"solid","bulk",{}}};
    addPhysics(slab,{"electrostatics","V",{{"permittivity","1"},{"charge_density","16"}}});
    slab.conditions={{"V","anode","fixed",{{10},"V"},{},{}},
                     {"V","cathode","fixed",{{0},"V"},{},{}}};
    Adaptation request;
    request.hp=true;
    request.control.quantity="mean";
    request.control.indicator="goal";
    auto r=solveAdaptiveMesh({"Dielectric",{slab}},{"gap",{"V"},{},{}},{},request,true);
    for (std::size_t i=0;i<r.history.size();++i) {
        const auto& level=r.history[i];
        std::cout << level.cells << " cells, " << level.dofs << " DOFs, "
                  << level.quantity << " V, predicted correction " << r.hp[i].goal << " V\n";
    }
    // The lifted P1 solution differs from 10*(1-x) + 8*x*(1-x)
    // by an exact quadratic bubble. Its mean correction is 4/3 V.
    return r.converged && std::abs(r.hp[0].goal-4./3)<1e-8 &&
           std::abs(r.history.back().quantity-19./3)<1e-8 ? 0:1;
}
