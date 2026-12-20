// C++20 host. No document model, Studio session, Qt or CAD kernel.
#include <penta/moving_transport.hpp>
#include <penta/fsi.hpp>
#include <penta/motion_view.hpp>
#include <cmath>
#include <iostream>
#include <penta/motion_restart.hpp>
#include <iomanip>
#include <string_view>

// Stream a full inlet ramp and 0.52 s beyond it without retaining a
// space-time volume. Change the plan here for mesh and time studies.
static int runRamp() {
    using namespace penta::mp;
    auto h=turekHron(2,0);
    h.plan.fluid.solver="direct";
    FsiFrame accepted;
    std::cout<<"time_s,x_m,y_m,drag_N,lift_N,min_J,iterations,residual_m\n"<<std::setprecision(12);
    for(int i=1;i<=252;++i) {
        h.plan.times={(i-1)*.01,i*.01};
        auto segment=i==1 ? solveFsi(h.fluid,h.solid,h.plan)
                          : solveFsiFrom(h.fluid,h.solid,h.plan,accepted);
        accepted=std::move(segment.frames.back());
        Point total{};
        for(std::size_t j=0;j<accepted.mesh.component.mesh.boundary.size();++j)
            if(accepted.mesh.component.mesh.boundary[j].tag>=4)
                for(int d=0;d<2;++d) total[d]+=accepted.flow.force.at(j)[d];
        const auto& points=accepted.solid.space.points;
        std::size_t tip=0;
        while(tip<points.size() && std::hypot(points[tip][0]-.6,points[tip][1]-.2)>1.e-10) ++tip;
        const auto u=accepted.solid.displacement.at(tip);
        if(!(accepted.mesh.minJacobian>0 && std::isfinite(u[1]))) return 1;
        std::cout<<accepted.time<<','<<u[0]<<','<<u[1]<<','<<total[0]<<','<<total[1]<<','
                 <<accepted.mesh.minJacobian<<','<<accepted.iterations<<','<<accepted.residual<<'\n';
    }
    return std::cout ? 0 : 1;
}
int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="--fsi2") return runRamp();
    if(argc!=1) return 2;
    using namespace penta::mp;
    Component c;
    c.name="chamber";
    c.mesh.dimension=2;
    c.mesh.vertices={{0,0},{1,0},{0,1}};
    c.mesh.cells={{{0,1,2}}};
    c.mesh.boundary={{{0,1}},{{1,2}},{{2,0}}};
    MotionStudy study;
    study.boundaries.push_back({"",{},[](Point x,double t){return Point{t*x[0],0};},{}});
    const auto mesh=moveMesh(c,study,.25);
    MotionTransport transport;
    transport.bulkValues={{1.}};
    const auto result=moveTransport(c,mesh.component,transport,.25);
    if(std::abs(result.bulkValues.at(0).at(0)-.8)>1.e-10 || mesh.gclError>1.e-10) return 1;
    auto benchmark=turekHron(1);
    auto response=solveFsi(benchmark.fluid,benchmark.solid,benchmark.plan);
    const auto& frame=response.frames.at(0);
    FieldView view;
    overlaySolid(view,frame.solid);
    std::cout<<"Concentration "<<result.bulkValues[0][0]<<", interface residual "<<frame.residual<<" m\n";
    return view.lines.empty() || frame.residual>1.e-7;
}
