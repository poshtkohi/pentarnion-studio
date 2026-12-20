#include "penta/flow_time.hpp"
#include "penta/interfaces.hpp"
#include "flow_linear.hpp"
#include "flow_transport_internal.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using namespace solid_detail;
FlowStudy driven(const Component& c,const FlowPlan& p,const Domain& dom,const std::vector<double>& temperature) {
    auto study=p.momentum;
    if (!p.buoyancy) return study;
    auto b=*p.buoyancy;
    study.extraForce=[b,&dom,&temperature,d=c.mesh.dimension,f=study.extraForce](Id cell,const Bary& bary,const Point& x,double t) {
        auto result=f?f(cell,bary,x,t):Point{};
        const auto& e=dom.elements.at(dom.elementOf.at(cell));
        double theta=0;
        for (int j=0;j<=d;++j) theta+=bary[j]*(temperature.at(e.cell.nodes[j])-b.reference);
        for (int a=0;a<d;++a) result[a]-=b.density*b.beta*b.gravity[a]*theta;
        return result;
    };
    return study;
}
struct Block {
    FlowLinearization momentum;
    TransportResult heat;
    std::vector<Entry> tangent;
    double vnorm=0,tnorm=0;
};
double norm(std::span<const double> values) {
    double result=0;
    for (auto x:values) {
        if (!std::isfinite(x)) throw std::runtime_error("Nonfinite coupled residual.");
        result=std::max(result,std::abs(x));
    }
    return result;
}
// A warm fluid's conservative heat equation contains capacity * T * div(u).
// That term can be much larger than the actual heat transport. For each
// thermal row remove its velocity projection onto the corresponding P1
// continuity row. Apply exactly the same row operation to the right hand
// side. This is an invertible left transformation of the Newton system.
// It preserves all physical balances and leaves the pressure datum and
// fixed temperature rows alone. The line search uses the original residual.
void conditionHeat(Matrix& a,Vector& rhs,const FlowLinearization& s,const Check& check) {
    const Id n=a.rows(),k=s.pressureColumns.size(),first=n-s.pressureMass.size();
    std::vector<long double> dotProduct(k),squared(n-first);
    for (Id j=k;j<first;++j) {
        poll(check,j);
        for (Matrix::InnerIterator e(a,j);e;++e) {
            const Id row=e.row();
            if (row<k) dotProduct[row]+=static_cast<long double>(e.value())*a.coeff(k+s.pressureColumns[row],j);
            if (row>=first) squared[row-first]+=static_cast<long double>(e.value())*e.value();
        }
    }
    std::vector<Entry> rows;
    rows.reserve(n+k);
    for (Id i=0;i<n;++i) rows.emplace_back(i,i,1.);
    for (Id i=0;i<k;++i) {
        const Id pressure=k+s.pressureColumns[i];
        const auto weight=squared.at(pressure-first);
        if (!weight || !dotProduct[i]) continue;
        const double factor=double(-dotProduct[i]/weight);
        if (!std::isfinite(factor)) throw std::runtime_error("Nonfinite buoyancy row scaling.");
        rows.emplace_back(i,pressure,factor);
    }
    Matrix transform(n,n);
    transform.setFromTriplets(rows.begin(),rows.end());
    a=transform*a;
    rhs=transform*rhs;
}
FlowFrame newton(const Component& c,const FlowPlan& p,const FlowStep& step,const FlowInitial& guess,
                 const FlowTransport& law,const TransportTime& time,const Check& check) {
    const auto& b=*p.buoyancy;
    const auto& m=p.momentum;
    if (m.method!="newton" || m.continuation!=1)
        throw std::invalid_argument("Monolithic buoyancy uses Newton with continuation=1.");
    const int d=c.mesh.dimension;
    auto dom=domainSupport(c,Entity::Region,"",check);
    auto values=guess.scalars.at(b.temperature);
    const Id k=values.size();
    // Temperature comes first, followed by reduced velocities and pressure.
    auto assemble=[&](auto& velocity,auto& pressure,auto& temperature,bool jac) {
        Block block;
        auto add=[&](Id r,Id col,double value) {
            if (!jac || value==0) return;
            if (block.tangent.size()>=m.limits.maxBytes/(6*sizeof(Entry)))
                throw std::length_error("Coupled flow tangent exceeds the requested memory limit.");
            block.tangent.emplace_back(r,col,value);
        };
        auto study=driven(c,p,dom,temperature);
        block.momentum=linearizeFlow(c,study,step,velocity,pressure,
            [&](Id row,Id col,double v) {add(k+row,k+col,v);},
            [&](Id row,Id cell,const Bary& bary,const Point&,const Point& derivative) {
                double v=0;
                for (int a=0;a<d;++a) v-=derivative[a]*b.gravity[a]*b.density*b.beta;
                const auto& e=dom.elements.at(dom.elementOf.at(cell));
                for (int j=0;j<=d;++j) add(k+row,e.cell.nodes[j],v*bary[j]);
            },check);
        auto& system=block.momentum;
        std::vector<std::vector<FlowDirection>> directions(system.velocity.size());
        for (const auto& dir:system.directions) directions.at(dir.node).push_back(dir);
        block.heat=linearizeTransport(c,system.space,system.velocity,law,temperature,time,add,
            [&](Id row,Id col,double v) {
                for (const auto& dir:directions.at(col/d)) add(row,k+dir.column,dir.axis[col%d]*v);
            },check);
        block.vnorm=norm(system.residual);
        block.tnorm=norm(block.heat.residual);
        return block;
    };
    auto block=assemble(guess.velocity,guess.pressure,values,true);
    const double vs=std::max(block.vnorm,1e-5), ts=std::max(block.tnorm,1e-5);
    auto merit=[&](const Block& r){return std::max(r.vnorm/vs,r.tnorm/ts);};
    FlowFrame frame;
    frame.time=step.time;
    Id iterations=0;
    std::vector<double> history;
    for (Id pass=0;;++pass) {
        if (check) check();
        auto& s=block.momentum;
        if (!time.a0 && !law.decay)
            flow_detail::requireTransportAnchors(s.space,block.tangent,check);
        double residual=merit(block);
        history.push_back(residual);
        if (residual<=m.tolerance) {
            auto study=driven(c,p,dom,values);
            frame.flow=evaluateFlow(c,study,step,s.velocity,s.pressure,check);
            frame.flow.residual=frame.coupledResidual=residual;
            frame.flow.iterations=frame.coupledIterations=pass;
            frame.flow.linearIterations=iterations;
            frame.flow.history=std::move(history);
            block.heat.values=values;
            frame.scalars.resize(p.scalars.size());
            frame.scalars[b.temperature]=std::move(block.heat);
            return frame;
        }
        if (pass>=m.maxNewton) throw std::runtime_error("Coupled buoyancy Newton iteration limit.");
        Id n=k+s.state.size();
        Matrix matrix(n,n);
        matrix.setFromTriplets(block.tangent.begin(),block.tangent.end());
        std::vector<Entry>().swap(block.tangent);
        Vector rhs(n);
        for (Id j=0;j<k;++j) rhs[j]=-block.heat.residual.at(j);
        for (Id j=k;j<n;++j) rhs[j]=-s.residual.at(j-k);
        SolidStudy settings;
        settings.limits=m.limits; settings.solver=m.solver; settings.tolerance=m.tolerance;
        if (settings.solver=="auto" && (n>6000 || Id(matrix.nonZeros())>settings.limits.maxBytes/256))
            settings.solver="gmres";
        const Vector mass=Eigen::Map<const Vector>(s.pressureMass.data(),s.pressureMass.size());
        if (settings.solver=="gmres") conditionHeat(matrix,rhs,s,check);
        auto delta=flow_detail::solveFlowBlock(matrix,rhs,mass,settings,iterations,check);
        bool accepted=false;
        for (double alpha=1;alpha>=1./1024;alpha*=.5) {
            auto v=s.velocity;
            auto pressure=s.pressure;
            auto candidate=values;
            for (Id j=0;j<k;++j) candidate[j]+=alpha*delta[j];
            for (auto& dir:s.directions) for (int a=0;a<d;++a)
                v.at(dir.node)[a]+=alpha*dir.axis[a]*delta[k+dir.column];
            for (Id j=0;j<pressure.size();++j) pressure[j]+=alpha*delta[k+s.pressureColumns.at(j)];
            auto next=assemble(v,pressure,candidate,false);
            if (merit(next)<residual) {
                values=std::move(candidate);
                block=assemble(v,pressure,values,true);
                accepted=true;
                break;
            }
        }
        if (!accepted) throw std::runtime_error("Buoyancy line search failed. Reduce the load, step size or use a segregated solve.");
    }
}
} // namespace

FlowFrame coupledFlowStep(const Component& c,const FlowPlan& p,const FlowStep& step,
                          const FlowInitial& guess,const FlowInitial& older,const Check& check) {
    if (check) check();
    FlowFrame out;
    out.time=step.time;
    const auto count=p.scalars.size();
    if (count>16 || (p.buoyancy && p.buoyancy->temperature>=count) || guess.scalars.size()!=count)
        throw std::invalid_argument("Invalid flow coupling fields.");
    const Id active=p.buoyancy?p.buoyancy->temperature:count;
    auto time=[&](Id index) {
        TransportTime t{step.bdf[0],step.bdf[1],step.bdf[2]};
        if (t.a1!=0) t.previous=guess.scalars.at(index);
        if (t.a2!=0) t.older=older.scalars.at(index);
        return t;
    };
    auto law=[&](Id index) {
        auto a=p.scalars[index].law;
        auto& profiles=p.scalars[index].profiles;
        for (Id j=0;j<profiles.size();++j) if (profiles[j])
            a.boundaries.at(j).profile=[fn=profiles[j],t=step.time](const Point& x){return fn(x,t);};
        return a;
    };
    out.scalars.resize(count);
    if (!p.buoyancy)
        out.flow=solveFlow(c,p.momentum,step,guess.velocity,guess.pressure,check);
    else if (p.buoyancy->monolithic)
        out=newton(c,p,step,guess,law(active),time(active),check);
    else {
        const auto& b=*p.buoyancy;
        auto domain=domainSupport(c,Entity::Region,"",check);
        auto theta=guess.scalars.at(active);
        auto velocity=guess.velocity;
        auto pressure=guess.pressure;
        for (Id pass=1;;++pass) {
            if (pass>p.momentum.maxNewton) throw std::runtime_error("Segregated buoyancy iteration limit.");
            auto m=driven(c,p,domain,theta);
            out.flow=solveFlow(c,m,step,velocity,pressure,check);
            auto& result=out.scalars[active];
            result=solveTransport(c,out.flow.space,out.flow.velocity,law(active),time(active),check);
            double err=0,scale=0;
            for (Id j=0;j<theta.size();++j) {
                const double diff=result.values.at(j)-theta[j];
                err=std::max(err,std::abs(diff));
                scale=std::max(scale,std::abs(theta[j]-b.reference));
                theta[j]+=b.relaxation*diff;
            }
            out.coupledIterations=pass;
            out.coupledResidual=err/std::max(scale,1.e-12);
            if (out.coupledResidual<=p.momentum.tolerance || err==0) break;
            velocity=out.flow.velocity; pressure=out.flow.pressure;
        }
    }
    for (Id i=0;i<count;++i) if (i!=active)
        out.scalars[i]=solveTransport(c,out.flow.space,out.flow.velocity,law(i),time(i),check);
    return out;
}
} // namespace penta::mp
