#include "penta/flow_time.hpp"
#include "penta/interfaces.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
void need(bool ok,const char* message) {
    if (!ok) throw std::invalid_argument(message);
}
FlowInitial stateOf(const FlowFrame& f) {
    FlowInitial s{f.flow.velocity,f.flow.pressure,{}};
    for (auto& a:f.scalars) s.scalars.push_back(a.values);
    return s;
}
double estimate(const FlowInitial& whole,const FlowInitial& half,int dim,const FlowPlan& p,int order) {
    double error=0;
    auto compare=[&](double a,double b) {
        error=std::max(error,std::abs(a-b)/(p.atol+p.rtol*std::max(std::abs(a),std::abs(b))));
    };
    for (Id i=0;i<whole.velocity.size();++i)
        for (int j=0;j<dim;++j) compare(whole.velocity[i][j],half.velocity[i][j]);
    for (Id i=0;i<whole.scalars.size();++i)
        for (Id j=0;j<whole.scalars[i].size();++j) compare(whole.scalars[i][j],half.scalars[i][j]);
    // Pressure is algebraic. Monitor velocity and each transported coordinate.
    // The accepted state is the full step. For variable-step BDF this
    // is a local error indicator, not a bound on the time history.
    return error*(order==1?2.:4./3.);
}
}
FlowHistory solveFlowStudy(const Component& c,const FlowPlan& p,const Check& check) {
    if (check) check();
    const auto& limits=p.momentum.limits;
    need(!c.mesh.cells.empty() && c.mesh.cells.size()<=limits.maxCells &&
         c.mesh.vertices.size()<=limits.maxDofs && p.scalars.size()<=16,"Flow study exceeds mesh or coordinate limits.");
    need(p.times.size()<=1000 && p.events.size()<=10000 && p.maxSteps>0 && p.maxSteps<=100000,
         "Invalid flow time or step budget.");
    if (p.buoyancy) {
        const auto& b=*p.buoyancy;
        need(b.temperature<p.scalars.size() && std::isfinite(b.density) && b.density>0 &&
            std::isfinite(b.beta) && std::isfinite(b.reference) && b.relaxation>0 && b.relaxation<=1,
            "Invalid buoyancy parameters.");
        for (auto g:b.gravity) need(std::isfinite(g),"Invalid gravity.");
    }
    need(std::isfinite(p.step) && p.step>=0 && std::isfinite(p.rtol) && p.rtol>0 &&
         std::isfinite(p.atol) && p.atol>0,"Invalid flow time controls.");
    auto dom=domainSupport(c,Entity::Region,"",check);
    auto space=buildSpace(c,dom,2,check);
    const Id n=space.points.size(), m=dom.points.size();
    need(n*dom.dimension+m*(1+p.scalars.size())<=limits.maxDofs,"Flow study exceeds total DOF limit.");
    const double storage=double(std::max<Id>(1,p.times.size()))*(n*96.+m*(96.+16.*p.scalars.size())+
        c.mesh.cells.size()*(sizeof(SpaceElement)+sizeof(DomainElement)+208.)+c.mesh.boundary.size()*56.);
    need(storage<=double(limits.maxBytes),"Too many saved flow states for memory budget.");
    FlowInitial current=p.initial;
    if (current.scalars.empty()) for (const auto& scalar:p.scalars)
        current.scalars.emplace_back(m,scalar.initial);
    if (current.velocity.empty()) current.velocity.resize(n);
    if (current.pressure.empty()) current.pressure.resize(m);
    need(current.velocity.size()==n && current.pressure.size()==m &&
         current.scalars.size()==p.scalars.size(),"Mismatched initial flow data.");
    for (const auto& row:current.scalars) {
        need(row.size()==m,"Invalid initial scalar size.");
        for (double x:row) need(std::isfinite(x),"Nonfinite initial scalar.");
    }
    FlowHistory saved;
    if (p.times.empty()) {
        need(!p.adaptive && !p.step && p.events.empty(),"Time controls require a transient study.");
        saved.frames.push_back(coupledFlowStep(c,p,{},current,{},check));
        return saved;
    }
    need(p.times.size()>=2 && std::isfinite(p.times[0]),"Specify at least two simulation times.");
    for (Id i=1;i<p.times.size();++i)
        need(std::isfinite(p.times[i]) && p.times[i]>p.times[i-1],"Require strictly increasing finite flow times.");
    double t=p.times.front(),h=p.step?p.step:p.times[1]-t,previous=0;
    for (Id i=0;i<p.events.size();++i)
        need(p.events[i]>t && p.events[i]<p.times.back() && (!i || p.events[i]>p.events[i-1]),
            "Specify strictly increasing event times inside the integration interval.");
    FlowStep first; first.time=t;
    first.bdf={1,-1,0};
    first.previous=current.velocity;
    // The initial frame is the declared state with essential velocity data
    // imposed. An incompatible inlet start gives an impulsive first step.
    FlowFrame initial;
    initial.time=t;
    initial.flow=evaluateFlow(c,p.momentum,first,current.velocity,current.pressure,check);
    const auto weights=p.scalars.empty()?std::vector<double>{}:buildSpace(c,dom,1,check).weights;
    for (auto& data:current.scalars) {
        auto& scalar=initial.scalars.emplace_back();
        scalar.values=data;
        const auto& law=p.scalars[initial.scalars.size()-1].law;
        for (Id j=0;j<m;++j) scalar.inventory+=weights[j]*law.capacity*data[j];
    }
    current=stateOf(initial);
    saved.frames.push_back(std::move(initial));
    FlowInitial older;
    Id attempts=0,event=0;
    auto advance=[&](double time,double dt,double oldDt,const FlowInitial& last,const FlowInitial& old) {
        FlowStep step;
        step.time=time;
        step.previous=last.velocity;
        step.bdf={1/dt,-1/dt,0};
        if (oldDt>0) {
            const double r=dt/oldDt;
            step.bdf={(1+2*r)/((1+r)*dt),-(1+r)/dt,r*r/((1+r)*dt)};
            step.older=old.velocity;
        }
        return coupledFlowStep(c,p,step,last,old,check);
    };
    for (Id i=1;i<p.times.size();++i) {
        const double target=p.times[i];
        while (t<target) {
            if (check) check();
            if (++attempts>p.maxSteps) throw std::runtime_error("Exceeded flow time step limit.");
            const double stop=event<p.events.size()?std::min(target,p.events[event]):target;
            double dt=std::min({h,stop-t,p.step?p.step:target-t});
            double end=t+dt;
            if (end>=stop || stop-end<=dt*1e-11) end=stop;
            dt=end-t;
            need(end>t && std::isfinite(dt) && (!p.adaptive || (t+dt/2>t && t+dt/2<end)),
                 "Flow step too small or not finite.");
            const double prev=p.bdf2 && dt<=2*previous?previous:0;
            auto result=advance(end,dt,prev,current,older);
            auto next=stateOf(result);
            double err=0;
            if (p.adaptive) {
                auto middle=stateOf(advance(t+dt/2,dt/2,prev,current,older));
                auto refined=advance(end,dt/2,prev?dt/2:0,middle,current);
                err=estimate(next,stateOf(refined),dom.dimension,p,prev?2:1);
                h=dt*std::clamp(.85*std::pow(std::max(err,1e-12),-1./(prev?3:2)),.2,2.);
                if (err>1) { ++saved.rejected; continue; }
            } else h=p.step?p.step:p.times.back()-p.times.front();
            older=std::move(current); current=std::move(next); previous=dt;
            saved.steps.push_back(dt); saved.errors.push_back(err); saved.stepTimes.push_back(end);
            t=end;
            if (event<p.events.size() && t==p.events[event]) { ++event; previous=0; }
            if (t==target) saved.frames.push_back(std::move(result));
        }
    }
    return saved;
}
} // namespace penta::mp
