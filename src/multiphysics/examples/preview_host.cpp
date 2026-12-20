#include <penta/preview.hpp>
#include <iostream>

// A small embedding example. Replace the rectangle tessellation with a
// host CAD kernel to support more constructors. No GUI or solver required.
int main() {
    using namespace penta::mp;
    const auto model=builder::parse(R"(
        real pitch=0.25;
        record panel=cadrectangle(0,0,4*pitch,2*pitch);
        record grid=cadmesh(panel,0.05);
        record m=mpmodel("Panel");
        m=mpcomponent(m,"main",grid);
        m=mpselect(m,"all","region");
        m=mpmaterial(m,"steel","all");
    )");
    auto plan=preview::plan(model,[](std::string_view call)->std::string_view {
        return call=="cadrectangle"?"rrrr":"";
    });
    preview::Display display;
    for (const auto& op:plan.operations) {
        const auto& n=op.numbers;
        const double x=n[0],y=n[1],w=n[2],h=n[3];
        scene::Body panel;
        panel.dimension=2;
        panel.points={{x,y,0},{x+w,y,0},{x+w,y+h,0},{x,y+h,0}};
        panel.triangles={{0,1,2},{0,2,3}};
        panel.edges={{0,1},{1,2},{2,3},{3,0}};
        preview::append(display,op,std::move(panel),{});
    }
    scene::BodyScene scene(std::move(display.bodies));
    const auto hit=scene.pick({0.75,0.25,1},{0,0,-1});
    if (!hit || display.steps.at(*hit)!=1) return 1;
    const auto& body=scene.bodies().at(*hit);
    std::cout << body.name << " / " << body.material << '\n';
    return body.name=="panel" && body.material=="steel" ? 0 : 1;
}
