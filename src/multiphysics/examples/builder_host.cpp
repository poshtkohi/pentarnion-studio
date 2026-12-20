#include <penta/builder_study.hpp>
#include <iostream>
int main() {
    using namespace penta::mp::builder;
    Model m;
    for (auto id:{"cadrectangle","cadmesh","mpmodel","mpcomponent","region","boundary",
                 "material","heat_transfer","fixed","stationary","mpsolve","mpplot"})
        m.steps.push_back(preset(id,m));
    auto run=prepare(parse(source(m)),true);
    if (run.program.steps.size()!=2 || run.grid.empty()) return 1;
    penta::mp::scene::Pick p;
    p.kind="boundary";
    p.tag=4;
    refine(m.steps.at(1),p,0.05);
    std::cout << source(m);
    return parse(source(m))==m?0:1;
}
