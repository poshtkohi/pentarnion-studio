// Fully developed planar Poiseuille flow. Standalone C++20, no UI.
#include <penta/flow_time.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
int main() {
    using namespace penta::mp;
    Component channel;
    auto& mesh=channel.mesh;
    mesh.dimension=2;
    for (int j=0;j<=4;++j) for (int i=0;i<=8;++i) mesh.vertices.push_back({.25*i,.25*j});
    for (std::size_t j=0;j<4;++j) for (std::size_t i=0;i<8;++i) {
        auto n=9*j+i;
        mesh.cells.push_back({{n,n+1,n+10}});
        mesh.cells.push_back({{n,n+10,n+9}});
        if (!i) mesh.boundary.push_back({{n,n+9},1});
        if (i==7) mesh.boundary.push_back({{n+1,n+10},2});
        if (!j) mesh.boundary.push_back({{n,n+1},3});
        if (j==3) mesh.boundary.push_back({{n+9,n+10},3});
    }
    channel.selections={{"left",Entity::Boundary,{1},{}},{"right",Entity::Boundary,{2},{}}};
    FlowPlan p;
    p.momentum.stokes=true;
    p.momentum.regions={{"",1,1}};
    p.momentum.boundaries={{"left","normal_pressure",{16,0}},{"right","normal_pressure"}};
    auto solution=solveFlowStudy(channel,p);
    const auto& flow=solution.frames.back().flow;
    double error=0,rate=0;
    for (std::size_t i=0;i<flow.velocity.size();++i) {
        const auto y=flow.space.points[i][1];
        error=std::max(error,std::hypot(flow.velocity[i][0]-4*y*(1-y),flow.velocity[i][1]));
    }
    for (std::size_t i=0;i<mesh.boundary.size();++i)
        if (mesh.boundary[i].tag==2) rate+=flow.flowRate[i];
    std::cout<<"Maximum speed error "<<error<<", outlet rate "<<rate<<" m^3/s\n";
    return error<1e-8 && std::abs(rate-2./3)<1e-8?0:1;
}
