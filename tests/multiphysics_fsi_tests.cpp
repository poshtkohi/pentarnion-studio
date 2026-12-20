#include "penta/motion_restart.hpp"
#include "multiphysics_ale_boxes.hpp"

namespace {
using namespace ale_test;

FsiPlan piston() {
    FsiPlan p;
    p.fluidBoundary="right";
    p.solidBoundary="left";
    p.fluid.regions={{"",1,1}};
    p.fluid.boundaries={{"left","pressure",{1}},{"sides","slip"}};
    p.solid.regions={{"",{"linear_elastic",{},1000,0},100}};
    p.solid.boundaries={{"right","fixed"},{"sides","roller",{},1}};
    p.solid.mode="plane_strain";
    p.absoluteTolerance=1e-12;
    p.tolerance=1e-8;
    return p;
}
void conservation(const FsiFrame& f) {
    for(int k=0;k<3;++k) near(f.force[k],f.transferred[k],1.e-11);
    near(f.work,f.transferredWork,1.e-12);
    expect(f.mesh.minJacobian>0 && f.iterations>1 && f.history.back()<f.history.front(),
           "Interface convergence failure.");
}
void stationary(int d,int order) {
    auto c=box(d,d==2?4:2),s=box(d,2,1);
    auto p=piston();
    p.solid.order=order;
    if(d==3) p.solid.mode="3d";
    const auto out=solveFsi(c,s,p);
    const auto& f=out.frames.at(0);
    conservation(f);
    near(f.force[0],1);
    near(f.work,.001);
    for(Id i=0;i<f.solid.displacement.size();++i) {
        near(f.solid.displacement[i][0],.001*(2-f.solid.space.points[i][0]));
        near(f.solid.displacement[i][1],0);
        near(f.solid.displacement[i][2],0);
    }
    for(double pressure:f.flow.pressure) near(pressure,1);
}
void transient() {
    auto c=box(2,3),s=box(2,2,1);
    auto p=piston();
    p.times={0,.05,.1};
    auto a=solveFsi(c,s,p);
    const auto& mid=a.frames[1];
    FsiFrame saved;
    saved.time=mid.time;
    saved.flow.velocity=mid.flow.velocity;
    saved.flow.pressure=mid.flow.pressure;
    saved.mesh.p2Displacement=mid.mesh.p2Displacement;
    saved.solid.displacement=mid.solid.displacement;
    saved.solidVelocity=mid.solidVelocity;
    saved.solidAcceleration=mid.solidAcceleration;
    auto tail=p;
    tail.times={.05,.1};
    tail.fluid.boundaries[0].profile=[](Point,double t)->Point {
        expect(t>.05,"Unexpected replay of a committed flow state.");
        return {1,0,0};
    };
    auto continuation=solveFsiFrom(c,s,tail,saved);
    const auto& end=continuation.frames.back();
    expect(end.flow.velocity==a.frames.back().flow.velocity && end.flow.pressure==a.frames.back().flow.pressure &&
           end.solid.displacement==a.frames.back().solid.displacement &&
           end.solidAcceleration==a.frames.back().solidAcceleration,"FSI restart changed solution.");
    saved.solidVelocity.clear();
    rejects([&]{solveFsiFrom(c,s,tail,saved);});
    p.method="newton";
    auto b=solveFsi(c,s,p);
    p.method="newton_krylov";
    const auto matrixFree=solveFsi(c,s,p);
    for(Id i=1;i<p.times.size();++i) {
        const auto& x=a.frames.at(i);
        const auto& y=b.frames.at(i);
        conservation(x);
        const auto& z=matrixFree.frames.at(i);
        conservation(z);
        near(z.force[0],y.force[0],1.e-7);
        near(z.kinetic,y.kinetic,1.e-9);
        conservation(y);
        near(x.velocityMismatch,0,1.e-8);
        near(y.velocityMismatch,0,1.e-8);
        expect(x.kinetic>0 && std::abs(x.force[0]-1)>1.e-5,"Missing two-way feedback.");
        for(Id j=0;j<x.solid.displacement.size();++j)
            near(x.solid.displacement[j][0],y.solid.displacement[j][0],1.e-10);
        near(x.force[0],y.force[0],1.e-7);
        near(x.kinetic,y.kinetic,1.e-9);
    }
    p.maxIterations=1;
    rejects([&]{solveFsi(c,s,p);});
    p.maxIterations=30;
    p.solidBoundary="right";
    rejects([&]{solveFsi(c,s,p);});
}
void largeTrace() {
    // 33 quadratic edges, 67 nodes, 2 coordinates each, two rollers.
    // A single layer suffices for the exact linear piston displacement.
    auto strip=[](int shift) {
        auto c=box(2,1,shift);
        auto& m=c.mesh;
        m.vertices.clear();
        m.cells.clear();
        m.boundary.clear();
        for(Id i=0;i<=33;++i) {
            m.vertices.push_back({double(shift),double(i)/33,0});
            m.vertices.push_back({double(shift+1),double(i)/33,0});
            if(!i) continue;
            const Id k=2*i;
            m.cells.push_back({{k-2,k-1,k+1}});
            m.cells.push_back({{k-2,k+1,k}});
            m.boundary.push_back({{k-2,k},1});
            m.boundary.push_back({{k-1,k+1},2});
        }
        m.boundary.push_back({{0,1},3});
        m.boundary.push_back({{66,67},3});
        return c;
    };
    auto c=strip(0),s=strip(1);
    auto p=piston();
    p.method="newton";
    rejects([&]{solveFsi(c,s,p);});
    p.method="newton_krylov";
    const auto a=solveFsi(c,s,p);
    const auto& f=a.frames.at(0);
    conservation(f);
    near(f.force[0],1);
    for(Id i=0;i<f.solid.displacement.size();++i)
        near(f.solid.displacement[i][0],.001*(2-f.solid.space.points[i][0]));
}
void benchmark() {
    auto h=turekHron(1);
    auto a=solveFsi(h.fluid,h.solid,h.plan);
    const auto& f=a.frames.front();
    conservation(f);
    Point total{};
    for(Id i=0;i<f.flow.force.size();++i) if(h.fluid.mesh.boundary[i].tag>=4)
        for(int k=0;k<2;++k) total[k]+=f.flow.force[i][k];
    // Published FSI1 reference with a coarse-grid regression allowance.
    near(total[0],14.295,.45);
    near(total[1],.7638,.05);
    bool found=false;
    for(Id j=0;j<f.solid.space.points.size();++j) {
        const auto& x=f.solid.space.points[j];
        if(std::hypot(x[0]-.6,x[1]-.2)<1.e-11) {
            near(f.solid.displacement[j][0],.0227e-3,2.e-6);
            near(f.solid.displacement[j][1],.8209e-3,4.e-5);
            found=true;
        }
    }
    expect(found,"Missing tip centre.");
    // FSI2 startup regression only. This short interval cannot establish
    // periodic amplitudes, frequencies or long-time stability.
    h=turekHron(2);
    auto b=solveFsi(h.fluid,h.solid,h.plan);
    expect(b.frames.size()==4,"Missing startup frames.");
    for(Id i=1;i<b.frames.size();++i) {
        conservation(b.frames[i]);
        expect(b.frames[i].kinetic>0,"Stationary beam in startup.");
    }
    near(b.frames.back().time,.006);
    rejects([]{turekHron(0);});
}
}

int main() try {
    stationary(2,1);
    stationary(2,2);
    stationary(3,1);
    transient();
    largeTrace();
    benchmark();
    std::cout<<"FSI checks passed.\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
