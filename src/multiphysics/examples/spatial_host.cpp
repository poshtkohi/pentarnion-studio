// A host application needs only the native multiphysics library and headers.
#include "penta/convergence.hpp"
#include "penta/physics.hpp"
#include <cmath>
#include <iostream>

int main() {
    using namespace penta::mp;
    Component c;
    c.name="plate";
    c.mesh={2,{{0,0},{1,0},{1,1},{0,1}},
            {{{0,1,2},1},{{0,2,3},1}},
            {{{0,3},1},{{1,2},2},{{0,1},3},{{2,3},3}},{}};
    c.selections={{"bulk",Entity::Region,{1},{}},{"hot",Entity::Boundary,{1},{}},
                  {"cold",Entity::Boundary,{2},{}}};
    c.materials={{"solid","bulk",{}}};
    addPhysics(c,{"heat_transfer","T",{{"conductivity","2"}}});
    c.conditions={{"T","hot","fixed",{{310},"K"},{},{}},
                  {"T","cold","fixed",{{300},"K"},{},{}}};

    // The affine solution T = 310 - 10*x K gives 20 W through the right edge.
    SpatialOptions options;
    options.adaptive=true;
    options.quantity="flux";
    options.boundary="cold";
    auto result=solveConvergence({"Slab",{c}},{"plate",{"T"},{},{}},{},options);
    for (const auto& h:result.history)
        std::cout << h.cells << " triangles, " << h.dofs << " DOFs, "
                  << h.quantity << " W through the cold face\n";
    return result.converged && std::abs(result.history.back().quantity-20)<1e-7 ? 0 : 1;
}
