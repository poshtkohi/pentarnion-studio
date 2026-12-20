#include <penta/motion_view.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace penta::mp;
namespace {
void expect(bool b) { if(!b) throw std::runtime_error("moving view check failed"); }
MovingSample frame(double t) {
    Component c;
    c.mesh.dimension=2;
    c.mesh.vertices={{t,0},{1+t,0},{t,1}};
    c.mesh.cells={{{0,1,2}}};
    auto s=buildSpace(c,buildDomain(c.mesh,Entity::Region),2);
    return {t,s,std::vector<Point>(s.points.size(),Point{1,0})};
}
}
int main() {
    std::vector<MovingSample> f{frame(0),frame(.3),frame(1)};
    std::vector<Point> seeds{{.2,.2},{.3,.3}};
    auto path=traceMoving(f,seeds,{.1,30,false});
    expect(path.offsets.size()==3 && path.time.back()==1);
    for(std::size_t i=0;i<seeds.size();++i) for(auto k=path.offsets[i];k<path.offsets[i+1];++k)
        expect(std::abs(path.points[k][0]-seeds[i][0]-path.time[k])<1.e-12);
    auto backwards=traceMoving(f,std::array<Point,1>{{{1.2,.2}}},{.25,10,true});
    expect(std::abs(backwards.points.back()[0]-.2)<1.e-12);
    SolidSolution wall;
    wall.space=f[0].space;
    wall.displacement.assign(wall.space.points.size(),{2,0});
    FieldView grid;
    overlaySolid(grid,wall);
    expect(!grid.lines.empty() && grid.lines.front()[0][0]>=2);
    f[1].space.elements[0].nodes[0]=2;
    try { (void)traceMoving(f,seeds); return 1; } catch(const std::invalid_argument&) {}
    std::cout<<"Moving trajectory and structural overlay passed\n";
}
