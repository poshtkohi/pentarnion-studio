#include "penta/motion_restart.hpp"
#include "flow_internal.hpp"
#include "penta/moving_restart.hpp"

namespace penta::mp {
namespace {
AleFlowResult runAle(const Component& c,const AleFlowPlan& p,const AleFlowFrame* restart,
                     const AleFlowFrame* prior,const Check& check) {
    using namespace flow_detail;
    need(p.times.size()>=2 && p.times.size()<=1000,"ALE flow requires 2 to 1000 times.");
    need(p.method=="be" || p.method=="bdf2","ALE flow uses be or bdf2.");
    for(Id i=0;i<p.times.size();++i)
        need(std::isfinite(p.times[i]) && (!i || p.times[i]>p.times[i-1]),
             "ALE flow times must be finite and strictly increasing.");
    const auto& limits=p.fluid.limits;
    const double bytes=p.times.size()*(c.mesh.vertices.size()*512.+
        c.mesh.cells.size()*(2.*(sizeof(SpaceElement)+sizeof(DomainElement))+1200.)+
        c.mesh.boundary.size()*180.);
    need(bytes<=limits.maxBytes,"Too many saved ALE flow states for the memory budget.");
    AleFlowResult result;
    auto& frames=result.frames;
    frames.reserve(p.times.size());
    if(restart) {
        need(restart->time==p.times.front(),"ALE restart must coincide with the first requested time.");
        auto& f=frames.emplace_back(*restart);
        auto restored=restoreMesh(c,p.motion,restart->mesh.p2Displacement,check);
        const auto n=restored.p2.points.size();
        need(f.flow.velocity.size()==n && f.flow.pressure.size()==restored.p2.domain.points.size(),
             "Invalid ALE restart field sizes.");
        if(prior) {
            need(std::isfinite(prior->time) && prior->time<restart->time &&
                 prior->flow.velocity.size()==n && prior->mesh.p2Displacement.size()==n,
                 "ALE BDF2 restart requires P2 velocity and displacement at an earlier time.");
            for(const auto& v:prior->mesh.p2Displacement) validate(v,c.mesh.dimension);
        }
        if(!f.mesh.p2.points.empty()) {
            need(f.mesh.p2.points==restored.p2.points,"The ALE restart mesh changed.");
            f.mesh.component=std::move(restored.component);
        } else f.mesh=std::move(restored);
        f.flow.space=f.mesh.p2;
    }
    for(Id i=frames.size();i<p.times.size();++i) {
        poll(check);
        FlowStep step;
        auto& frame=frames.emplace_back();
        frame.time=step.time=p.times[i];
        auto& mesh=frame.mesh;
        if(!i) {
            mesh=moveMesh(c,p.motion,step.time,nullptr,step.time,check);
            // Only a total displacement is known at the first instant.
            // Start moving walls from rest until there are two configurations.
            auto u=p.initialVelocity;
            auto pressure=p.initialPressure;
            if(u.empty()) u.resize(mesh.p2.points.size());
            if(pressure.empty()) pressure.resize(mesh.p2.domain.points.size());
            step.meshVelocity=mesh.p2Velocity;
            frame.flow=evaluateFlow(mesh.component,p.fluid,step,u,pressure,check);
            continue;
        }
        const auto& old=frames[i-1];
        mesh=moveMesh(c,p.motion,step.time,&old.mesh.component,old.time,check);
        step.previous=old.flow.velocity;
        const auto dt=step.time-old.time;
        step.bdf={1/dt,-1/dt,0};
        if((i>1 || prior) && p.method=="bdf2") {
            const auto& older=i>1?frames[i-2]:*prior;
            const double ratio=dt/(old.time-older.time);
            step.older=older.flow.velocity;
            step.bdf={(1+2*ratio)/((1+ratio)*dt),-(1+ratio)/dt,ratio*ratio/((1+ratio)*dt)};
            // Differentiate the mesh map and the field at the same times.
            // Subtract displacements first to retain accuracy for small motion.
            auto derivative=[&](auto& w,const auto& a,const auto& b,const auto& z){
                for(Id j=0;j<a.size();++j) for(int k=0;k<3;++k)
                    w[j][k]=step.bdf[0]*(a[j][k]-b[j][k])+step.bdf[2]*(z[j][k]-b[j][k]);
            };
            derivative(mesh.p2Velocity,mesh.p2Displacement,old.mesh.p2Displacement,older.mesh.p2Displacement);
            for(Id j=0;j<mesh.velocity.size();++j) mesh.velocity[j]=mesh.p2Velocity[mesh.p2.domain.local[j]];
        }
        step.meshVelocity=mesh.p2Velocity;
        frame.flow=solveFlow(mesh.component,p.fluid,step,old.flow.velocity,old.flow.pressure,check);
    }
    return result;
}
} // namespace

AleFlowResult solveAleFlow(const Component& c,const AleFlowPlan& p,const Check& check) {
    return runAle(c,p,nullptr,nullptr,check);
}
AleFlowResult solveAleFlowFrom(const Component& c,const AleFlowPlan& p,const AleFlowFrame& restart,
                               const AleFlowFrame* older,const Check& check) {
    return runAle(c,p,&restart,older,check);
}
} // namespace penta::mp
