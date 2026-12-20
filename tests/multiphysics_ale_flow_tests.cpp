#include "penta/motion_restart.hpp"
#include "multiphysics_ale_boxes.hpp"

namespace {
using namespace ale_test;

void translatedShear(int d,bool stokes) {
    const auto c=box(d,2);
    AleFlowPlan p;
    p.times={0,.05,.12,.2};
    p.method="bdf2";
    p.fluid.stokes=stokes;
    p.fluid.regions={{"",1,1}};
    auto shear=[](Point x,double)->Point { return {.4*x[1],0,0}; };
    p.fluid.boundaries={{"all","velocity",{},shear}};
    p.motion.boundaries={{"all",{},[](Point,double t)->Point {return {0,.1*t+.3*t*t,0};},{}}};
    auto original=moveMesh(c,p.motion,0);
    for(const auto& x:original.p2.points) p.initialVelocity.push_back(shear(x,0));
    // u(x,t)=0.4 y e_x. Its ALE time derivative is exactly cancelled by
    // -w.grad(u). Missing the coordinate term changes the pressure gradient.
    const auto h=solveAleFlow(c,p);
    expect(h.frames.size()==4,"Missing ALE outputs.");
    auto snapshot=[](const AleFlowFrame& f) {
        AleFlowFrame s;
        s.time=f.time;
        s.flow.velocity=f.flow.velocity;
        s.flow.pressure=f.flow.pressure;
        s.mesh.p2Displacement=f.mesh.p2Displacement;
        return s;
    };
    auto a=snapshot(h.frames[1]),b=snapshot(h.frames[2]);
    auto tail=p;
    tail.times={.12,.2};
    tail.motion.boundaries[0].profile=[](Point,double t)->Point {
        expect(t>.12,"Unexpected replay of a committed motion step.");
        return {0,.1*t+.3*t*t,0};
    };
    auto resumed=solveAleFlowFrom(c,tail,b,&a);
    const auto& end=resumed.frames.back();
    expect(end.flow.velocity==h.frames.back().flow.velocity && end.flow.pressure==h.frames.back().flow.pressure &&
           end.mesh.p2Velocity==h.frames.back().mesh.p2Velocity,"ALE restart lost history.");
    rejects([&]{solveAleFlowFrom(c,tail,b,&b);});
    for(Id n=0;n<h.frames.size();++n) {
        const auto& f=h.frames[n];
        near(f.time,p.times[n]);
        near(f.mesh.minJacobian,1);
        near(f.flow.divergenceL2,0);
        for(Id j=0;j<f.flow.velocity.size();++j) {
            auto exact=shear(f.flow.space.points[j],0);
            for(int k=0;k<d;++k) near(f.flow.velocity[j][k],exact[k]);
            if(n>1) near(f.mesh.p2Velocity[j][1],.1+.6*f.time);
        }
        for(auto q:f.flow.pressure) near(q,0);
    }
}
void movingWall() {
    const auto c=box(2,3);
    AleFlowPlan p;
    p.times={0,.1};
    p.fluid.regions={{"",1,1}};
    p.fluid.bodyForce={.1,0,0};
    p.fluid.boundaries={{"all","moving_wall"}};
    p.motion.boundaries={{"all",{},[](Point,double t)->Point {return {.1*t*t,0,0};},{}}};
    auto h=solveAleFlow(c,p);
    for(const auto& u:h.frames.back().flow.velocity) {
        near(u[0],.01);
        near(u[1],0);
    }
    for(double q:h.frames.back().flow.pressure) near(q,0);
    rejects([&]{solveFlow(c,p.fluid);});
    p.times={0,.1,.1};
    rejects([&]{solveAleFlow(c,p);});
    p.times={0,.1};
    p.method="invalid";
    rejects([&]{solveAleFlow(c,p);});
}
}

int main() try {
    translatedShear(2,false);
    translatedShear(2,true);
    translatedShear(3,false);
    movingWall();
    std::cout<<"ALE flow checks passed.\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
