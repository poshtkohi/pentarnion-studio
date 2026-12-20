#include "penta/fluid_structure.hpp"
#include "penta/streamlines.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id=std::size_t;
int checks=0;
void expect(bool ok,const char* msg) {
    ++checks;
    if (!ok) throw std::runtime_error(msg);
}
void near(double actual,double expected,double tol=1e-10) {
    ++checks;
    if (!(std::abs(actual-expected)<=tol))
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(actual));
}
void rejects(auto fn) {
    ++checks;
    try { fn(); } catch (const std::exception&) { return; }
    throw std::runtime_error("Expected a diagnostic.");
}

Component strip(Id n,bool fluid) {
    // Three fluid faces in metres against two solid faces in millimetres.
    // The shared horizontal edge is y=0. The fixed support is y=1 m.
    Component c;
    c.name=fluid?"liquid":"block";
    c.lengthUnit=fluid?"m":"mm";
    auto& mesh=c.mesh;
    mesh.dimension=2;
    const double unit=fluid?1.:1000.;
    for (Id i=0;i<=n;++i) {
        mesh.vertices.push_back({unit*i/n,fluid?-unit:0.});
        mesh.vertices.push_back({unit*i/n,fluid?0.:unit});
    }
    for (Id a=0;a<2*n;a+=2) {
        mesh.cells.push_back({{a,a+2,a+1}});
        mesh.cells.push_back({{a+1,a+2,a+3}});
        mesh.boundary.push_back({{a,a+2},1});
        mesh.boundary.push_back({{a+3,a+1},2});
    }
    mesh.boundary.push_back({{1,0},3});
    mesh.boundary.push_back({{2*n,2*n+1},4});
    c.selections={{"bottom",Entity::Boundary,{1},{}},{"top",Entity::Boundary,{2},{}}};
    return c;
}
void projection() {
    const auto fluid=strip(3,true);
    const auto solid=strip(2,false);
    // Unselected faces carry unrelated forces. Each selected face holds
    // its own integrated load, independent of how the two meshes line up.
    std::vector<Point> force(fluid.mesh.boundary.size(),{77,41});
    force[1]={1,1};
    force[3]={2,2};
    force[5]={3,4};
    const double torque=(1.+3.*2+5.*4)/6;
    for (int order:{1,2}) {
        auto load=projectFluidLoad(fluid,"top",force,solid,"bottom",order);
        SolidStudy study;
        study.order=order;
        study.mode="plane_stress";
        ElasticMaterial elastic;
        elastic.young=1.e6;
        elastic.poisson=.25;
        study.regions={{"",elastic}};
        study.boundaries={{"top","fixed"}};
        study.nodalLoads=load;
        const auto sol=solveSolid(solid,study);
        expect(sol.space.points.size()==load.size(),"Nodal projection must use the solid space.");
        double fx=0,fy=0,moment=0;
        for (Id j=0;j<load.size();++j) {
            const auto& x=sol.space.points[j];
            if (x[1]>0) near(std::hypot(load[j][0],load[j][1]),0);
            near(load[j][2],0);
            fx+=load[j][0];
            fy+=load[j][1];
            moment+=x[0]*load[j][1]-x[1]*load[j][0];
        }
        near(fx,6); near(fy,7); near(moment,torque);
        near(sol.applied[0],6); near(sol.applied[1],7);
        near(sol.reaction[0],-6); near(sol.reaction[1],-7);
        near(sol.moment[2],-torque);
        expect(sol.energy>0,"Projected force should deform the body.");
    }
    auto shifted=solid;
    for (auto& x:shifted.mesh.vertices) x[0]+=5;
    rejects([&]{projectFluidLoad(fluid,"top",force,shifted,"bottom");});
    auto thin=solid;
    thin.thickness={{.8},"m"};
    rejects([&]{projectFluidLoad(fluid,"top",force,thin,"bottom");});
    rejects([&]{projectFluidLoad(fluid,"top",force,solid,"top");});
    rejects([&]{projectFluidLoad(fluid,"top",force,solid,"bottom",3);});
    rejects([&]{projectFluidLoad(fluid,"",force,solid,"bottom");});
    rejects([&]{projectFluidLoad(fluid,"top",force,solid,"bottom",2,[]{throw std::runtime_error("cancel");});});
    force[1][2]=1;
    rejects([&]{projectFluidLoad(fluid,"top",force,solid,"bottom");});
    force[1][2]=0;
    force[1][1]=std::numeric_limits<double>::infinity();
    rejects([&]{projectFluidLoad(fluid,"top",force,solid,"bottom");});
    force.pop_back();
    rejects([&]{projectFluidLoad(fluid,"top",force,solid,"bottom");});
}

void traces(int d) {
    Component c;
    if (d==2) c=strip(3,false);
    else {
        c.name="tetrahedron";
        c.mesh={3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{{0,1,2,3}}},
                {{{1,2,3}},{{0,2,3}},{{0,1,3}},{{0,1,2}}},{}};
    }
    auto mesh=c.mesh;
    for (auto& x:mesh.vertices) for (auto& a:x) a*=scaleToSI(c.lengthUnit,"m");
    const auto s=buildSpace(c,buildDomain(mesh,Entity::Region),2);
    const std::array<Point,2> seeds{{{.1,.1,d==2?0.:.1},{.15,.2,d==2?0.:.09}}};
    std::vector<Point> initial,final;
    for (const auto& p:s.points) {
        // Quadratic transverse profile, constant along each streamline.
        initial.push_back({.2+p[1]*p[1],0,0});
        final.push_back({.4+p[1]*p[1],0,d==2?0.:.1});
    }
    std::array<FlowSample,2> frames{{{0,initial},{1,final}}};
    const auto steady=std::span(frames).first(1);
    auto line=traceFlow(s,steady,seeds,{.04,10,false});
    expect(line.offsets==std::vector<Id>({0,11,22}),"Separate streamline offsets.");
    for (Id j=0;j<2;++j) for (Id i=0;i<=10;++i) {
        const auto k=line.offsets[j]+i;
        const auto& x=seeds[j];
        near(line.points[k][0],x[0]+.04*i);
        near(line.points[k][1],x[1]);
        near(line.points[k][2],x[2]);
        near(line.time[k],0);
        near(line.speed[k],.2+x[1]*x[1]);
    }
    const auto segments=flowGeometry(line);
    expect(segments.lines.size()==20,"A segment should never bridge two seeds.");
    near(segments.lines.at(10)[0][0],seeds[1][0]);
    const auto particle=traceFlow(s,frames,seeds,{.125,20,false});
    expect(particle.offsets==std::vector<Id>({0,9,18}),"Pathline must stop at the final frame.");
    for (Id j=0;j<2;++j) for (Id i=0;i<=8;++i) {
        const auto k=particle.offsets[j]+i;
        const auto& x=seeds[j];
        const double t=.125*i,u=.2+x[1]*x[1],w=d==2?0.:.1;
        near(particle.time[k],t);
        near(particle.points[k][0],x[0]+u*t+.1*t*t);
        near(particle.points[k][1],x[1]);
        near(particle.points[k][2],x[2]+.5*w*t*t);
        near(particle.speed[k],std::hypot(u+.2*t,w*t));
    }
    std::array<Point,1> tip{{particle.points[8]}};
    auto reversed=traceFlow(s,frames,tip,{.125,20,true});
    near(reversed.time.back(),0);
    for (int a=0;a<d;++a) near(reversed.points.back()[a],seeds[0][a]);
    if (d==3) {
        const auto tubes=flowGeometry(particle,.01);
        expect(tubes.points.size()==particle.points.size()*8 &&
               tubes.scalars.size()==tubes.points.size() && tubes.triangles.size()==16*16,
               "Streamtube ring, scalar and triangle counts.");
        for (Id i=0;i<tubes.points.size();++i) {
            auto p=tubes.points[i];
            const auto& x=particle.points[i/8];
            near(std::hypot(p[0]-x[0],p[1]-x[1],p[2]-x[2]),.01);
            near(tubes.scalars[i],particle.speed[i/8]);
        }
        for (auto tri:tubes.triangles) {
            expect(*std::max_element(tri.begin(),tri.end())<tubes.points.size(),"Invalid tube vertex.");
            expect(tri[0]/72==tri[1]/72 && tri[1]/72==tri[2]/72,"Tube bridges separate paths.");
        }
    }
    // A long step spans a change in slope at t=1/4. Separate forward
    // and reverse traces must integrate both linear segments exactly.
    const std::array<FlowSample,3> pulse{{{0,initial},{.25,final},{1,initial}}};
    const auto rising=traceFlow(s,pulse,seeds,{1.,3,false});
    near(rising.time.at(1),.25);
    near(rising.points.at(2)[0],.1+.21+.1);
    near(rising.points.at(2)[2],d==2?0.:.15);
    tip[0]=rising.points.at(2);
    const auto falling=traceFlow(s,pulse,tip,{1.,3,true});
    near(falling.time.at(1),.25);
    near(falling.points.at(2)[0],.1);
    near(falling.points.at(2)[2],seeds[0][2]);
    // A valid seed may leave the body at the first RK substep.
    const auto shortPath=traceFlow(s,steady,seeds,{3.,3,false});
    expect(shortPath.offsets==std::vector<Id>{0,1,2},"An immediate outlet must keep each valid seed.");
    expect(flowGeometry(shortPath).lines.empty(),"One vertex has no line segment.");
    rejects([&]{traceFlow(s,frames,std::array<Point,1>{{{2,2,0}}});});
    rejects([&]{traceFlow(s,frames,seeds,{-.1,3});});
    rejects([&]{traceFlow(s,frames,seeds,{.1,10001});});
    rejects([&]{traceFlow(s,frames,seeds,{},[]{throw std::runtime_error("cancel");});});
    rejects([&]{flowGeometry(line,-.01);});
    line.offsets.back()--;
    rejects([&]{flowGeometry(line);});
    frames[1].time=0;
    rejects([&]{traceFlow(s,frames,seeds);});
    frames[1].time=1;
    frames[1].velocity=std::span(final).first(2);
    rejects([&]{traceFlow(s,frames,seeds);});
}
} // namespace
int main() {
    try {
        projection();
        traces(2);
        traces(3);
        std::cout<<checks<<" load transfer and trajectory checks passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<"After "<<checks<<" checks: "<<e.what()<<'\n';
        return 1;
    }
}
