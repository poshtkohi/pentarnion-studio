#include "penta/motion_restart.hpp"
#include "penta/nonlinear.hpp"
#include "penta/moving_restart.hpp"
#include "penta/interfaces.hpp"
#include "mechanics_internal.hpp"
#include <Eigen/LU>

namespace penta::mp {
namespace {
using namespace solid_detail;
using FieldValues=std::vector<Point>;

std::vector<Id> traceDofs(const Space& volume,const Space& side) {
    std::vector<Id> ids(side.points.size());
    for(Id i=0;i<side.domain.vertices.size();++i) ids[i]=volume.domain.local.at(side.domain.vertices[i]);
    for(const auto& [edge,i]:side.edges) ids[i]=volume.edges.at(edge);
    return ids;
}
Point outward(const Space& volume,const Space& side,const std::vector<Id>& ids,Id row,const Bary& b) {
    const Id owner=side.domain.elements[row].owners[0];
    const auto& e=side.elements[row];
    const auto& cell=volume.elements.at(volume.domain.elementOf.at(owner));
    const int d=cell.geometry.dim;
    Bary bary{};
    int missing=-1;
    for(int i=0;i<=d;++i) {
        bool present=false;
        for(int j=0;j<d;++j) if(cell.nodes[i]==ids[e.nodes[j]]) {
            present=true;
            bary[i]=b[j];
        }
        if(!present) missing=i;
    }
    need(missing>=0,"Invalid interface connectivity.");
    Point n=evaluateSpace(e,b).normal;
    if(dot(mapGeometry(cell.geometry,bary).gradients[missing],n)>0) for(double& v:n) v=-v;
    return n;
}

struct Term { Id node; double weight; };
struct Direction { Id node; Point axis; };
struct Interface {
    std::vector<bool> selected;
    std::vector<Id> fluidNodes;
    std::vector<std::vector<Term>> rows;
    std::vector<Direction> directions;
    FieldValues lift;
    double scale=0;
    Id fluidDofs=0;

    Interface(const Component& fluid,const Component& solid,const FsiPlan& p,const Check& check) {
        const auto fv=buildSpace(fluid,domainSupport(fluid,Entity::Region,"",check),2,check);
        const auto sv=buildSpace(solid,domainSupport(solid,Entity::Region,"",check),p.solid.order,check);
        const auto fs=buildSpace(fluid,domainSupport(fluid,Entity::Boundary,p.fluidBoundary,check),2,check);
        const auto ss=buildSpace(solid,domainSupport(solid,Entity::Boundary,p.solidBoundary,check),p.solid.order,check);
        need(fs.measure>0 && std::abs(fs.measure-ss.measure)<=1e-7*fs.measure,
             "FSI interface areas must agree, including the thickness in 2D.");
        need(double(fs.elements.size())*ss.elements.size()<=1.e7,"FSI trace search exceeds the interface budget.");
        fluidDofs=fv.points.size();
        fluidNodes=traceDofs(fv,fs);
        const auto solidNodes=traceDofs(sv,ss);
        const int d=fluid.mesh.dimension;
        Bary middle{};
        std::fill_n(middle.begin(),d,1./d);
        selected.assign(fluid.mesh.boundary.size(),false);
        scale=std::numeric_limits<double>::max();
        for(Id i=0;i<fs.elements.size();++i) {
            poll(check,i);
            const auto& e=fs.elements[i];
            selected.at(fs.domain.elements[i].parent)=true;
            const auto [j,b]=locate(ss,evaluateSpace(e,middle).point,check);
            need(dot(outward(fv,fs,fluidNodes,i,middle),outward(sv,ss,solidNodes,j,b))<-.99999,
                 "FSI patches must have opposing outward normals.");
            for(int a=0;a<d;++a) for(int k=0;k<a;++k) {
                auto delta=fs.points[e.nodes[a]];
                add(delta,-1,fs.points[e.nodes[k]]);
                scale=std::min(scale,std::sqrt(dot(delta,delta)));
            }
        }
        for(const auto& x:ss.points) locate(fs,x,check);
        // Reference-space trace map T. For nonmatching meshes an individual
        // row can involve every local solid shape function. Apply its exact
        // transpose to *integrated* fluid nodal forces, without relumping.
        for(const auto& x:fs.points) {
            auto& row=rows.emplace_back();
            const auto [j,b]=locate(ss,x,check);
            const auto& e=ss.elements[j];
            const auto q=evaluateSpace(e,b);
            for(int k=0;k<e.count;++k) if(std::abs(q.values[k])>1.e-14)
                row.push_back({solidNodes[e.nodes[k]],q.values[k]});
        }
        const auto support=supports(solid,p.solid,sv,check,p.times.empty());
        lift.resize(sv.points.size());
        for(Id node:solidNodes) {
            const auto& f=support.frames.at(node);
            lift[node]=f.prescribed;
            for(int i=0;i<f.nfree;++i) directions.push_back({node,f.free[i]});
        }
        need(!directions.empty(),"FSI interface has no free displacement directions.");
        need(p.method!="newton" || directions.size()<=128,
             "Condensed FSI Newton is limited to 128 free interface coordinates. Use newton_krylov, aitken or a coarser solid trace.");
    }
    FieldValues expand(const Vector& x) const {
        FieldValues y=lift;
        Id i=0;
        for(const auto& [j,n]:directions) add(y[j],x[i++],n);
        return y;
    }
    Vector reduce(const FieldValues& y) const {
        Vector x(directions.size());
        Id i=0;
        for(const auto& [j,n]:directions) x[i++]=dot(n,y.at(j));
        return x;
    }
    Point sample(Id row,const FieldValues& y) const {
        Point v{};
        for(const auto& a:rows[row]) add(v,a.weight,y.at(a.node));
        return v;
    }
};

struct Trial {
    FsiFrame frame;
    DynamicState state;
    Vector defect;
    double scale=0;
};

struct Coupled {
    const Component& fluid;
    const Component& solid;
    const FsiPlan& plan;
    const Interface& trace;
    const Check& check;

    // Eliminate the interior mesh, Taylor-Hood variables and solid variables
    // at a common trial trace x. No trial mutates the last accepted state.
    Trial evaluate(double time,const Vector& x,const FsiFrame* previous,const DynamicState* committed,
                   const FlowSolution* guess) const {
        poll(check);
        Trial trial;
        auto& out=trial.frame;
        out.time=time;
        const double dt=previous?time-previous->time:0;
        const bool initial=!previous && !plan.times.empty();
        auto field=trace.expand(x);
        auto grid=plan.motion;
        auto& motion=grid.boundaries.emplace_back();
        motion.selection=plan.fluidBoundary;
        motion.p2Displacement.resize(trace.fluidDofs);
        for(Id j=0;j<trace.rows.size();++j) motion.p2Displacement[trace.fluidNodes[j]]=trace.sample(j,field);
        auto& mesh=out.mesh;
        mesh=moveMesh(fluid,grid,time,previous?&previous->mesh.component:nullptr,previous?previous->time:time,check);
        auto ambient=plan.fluid;
        ambient.boundaries.push_back({plan.fluidBoundary,"moving_wall"});
        FlowStep step;
        step.time=time;
        step.meshVelocity=mesh.p2Velocity;
        FieldValues wall=mesh.p2Velocity;
        if(previous) {
            step.previous=previous->flow.velocity;
            step.bdf={1/dt,-1/dt,0};
            // The BE mesh derivative enters convection. No slip is imposed
            // at the physical endpoint velocity of the Newmark solid.
            for(Id j=0;j<trace.rows.size();++j) {
                auto& v=wall[trace.fluidNodes[j]];
                v=motion.p2Displacement[trace.fluidNodes[j]];
                add(v,-1,trace.sample(j,committed->solid.displacement));
                for(double& a:v) a*=2/dt;
                add(v,-1,trace.sample(j,committed->velocity));
            }
            step.wallVelocity=wall;
        }
        FieldValues loads(trace.fluidDofs);
        step.wallLoad=[&](Id face,Id node,const Point& f) {
            if(trace.selected.at(face)) add(loads.at(node),1,f);
        };
        if(initial) {
            auto u=plan.initialVelocity;
            auto pressure=plan.initialPressure;
            if(u.empty()) u.resize(trace.fluidDofs);
            if(pressure.empty()) pressure.resize(mesh.p2.domain.points.size());
            out.flow=evaluateFlow(mesh.component,ambient,step,u,pressure,check);
        } else {
            if(!guess && previous) guess=&previous->flow;
            out.flow=solveFlow(mesh.component,ambient,step,guess?guess->velocity:plan.initialVelocity,
                               guess?guess->pressure:plan.initialPressure,check);
        }
        DynamicStudy structural;
        structural.solid=plan.solid;
        structural.massDamping=plan.massDamping;
        structural.stiffnessDamping=plan.stiffnessDamping;
        auto& rhs=structural.solid.nodalLoads;
        if(rhs.empty()) rhs.resize(trace.lift.size());
        FieldValues transferred(rhs.size());
        for(Id j=0;j<trace.rows.size();++j) {
            const Id k=trace.fluidNodes[j];
            add(out.force,1,loads[k]);
            auto delta=motion.p2Displacement[k];
            if(previous) add(delta,-1,trace.sample(j,committed->solid.displacement));
            out.work+=dot(delta,loads[k]);
            for(const auto& a:trace.rows[j]) add(transferred[a.node],a.weight,loads[k]);
            auto mismatch=wall[k];
            add(mismatch,-1,out.flow.velocity[k]);
            need(dot(mismatch,mismatch)<1.e-20,"FSI boundary conflicts with a stationary wall. Clamp shared endpoints or prescribe compatible side conditions.");
        }
        for(Id i=0;i<rhs.size();++i) {
            add(rhs[i],1,transferred[i]);
            add(out.transferred,1,transferred[i]);
            auto delta=field[i];
            if(previous) add(delta,-1,committed->solid.displacement[i]);
            out.transferredWork+=dot(delta,transferred[i]);
        }
        if(initial) {
            trial.state=initialDynamics(solid,structural,check);
            trial.state.time=time;
        } else if(previous) trial.state=stepDynamics(solid,structural,*committed,dt,check);
        else trial.state.solid=solveSolid(solid,structural.solid,check);
        const auto& response=trial.state.solid.displacement;
        trial.defect=trace.reduce(response)-x;
        need(trial.defect.allFinite(),"Nonfinite interface displacement.");
        out.residual=trial.defect.lpNorm<Eigen::Infinity>();
        trial.scale=x.lpNorm<Eigen::Infinity>();
        for(Id j=0;j<trace.rows.size();++j) {
            const Id k=trace.fluidNodes[j];
            auto mismatch=trace.sample(j,response);
            add(mismatch,-1,motion.p2Displacement[k]);
            out.residual=std::max(out.residual,std::sqrt(dot(mismatch,mismatch)));
            if(previous) {
                auto slip=trace.sample(j,trial.state.velocity);
                add(slip,-1,out.flow.velocity[k]);
                out.velocityMismatch=std::max(out.velocityMismatch,std::sqrt(dot(slip,slip)));
            }
        }
        return trial;
    }

    // A directional product re-solves the fluid and solid at a perturbed
    // trace, always using the same committed state as the current residual.
    Vector correction(double time,const Vector& x,const FsiFrame* previous,
                      const DynamicState* state,const Trial& trial) const {
        const auto perturb=[&](const Vector& candidate) {
            return evaluate(time,candidate,previous,state,&trial.frame.flow).defect;
        };
        if(plan.method=="newton_krylov") {
            Limits limits=plan.fluid.limits;
            limits.maxBytes=std::min(limits.maxBytes,plan.solid.limits.maxBytes);
            limits.maxDofs=std::min(limits.maxDofs,plan.solid.limits.maxDofs);
            limits.maxIterations=std::min<Id>({limits.maxIterations,plan.solid.limits.maxIterations,96});
            limits.tolerance=1.e-4;
            const Vector rhs=-trial.defect;
            const auto op=[&](std::span<const double> direction,std::span<double> out) {
                Eigen::Map<const Vector> v(direction.data(),x.size());
                Eigen::Map<Vector> y(out.data(),x.size());
                const double rho=v.lpNorm<Eigen::Infinity>();
                if(rho==0) { y.setZero(); return; }
                const double h=1.e-6*std::max(trace.scale,x.lpNorm<Eigen::Infinity>())/rho;
                y=(perturb(x+h*v)-trial.defect)/h;
            };
            auto step=solveKrylov(op,{rhs.data(),Id(rhs.size())},limits,check);
            return Eigen::Map<const Vector>(step.values.data(),x.size());
        }
        Eigen::MatrixXd jac(x.size(),x.size());
        for(Eigen::Index j=0;j<x.size();++j) {
            const double h=1.e-6*std::max(trace.scale,std::abs(x[j]));
            Vector candidate=x;
            candidate[j]+=h;
            jac.col(j)=(perturb(candidate)-trial.defect)/h;
        }
        const auto lu=jac.fullPivLu();
        need(lu.isInvertible(),"Singular condensed FSI tangent. Check interface supports and time step.");
        return lu.solve(-trial.defect);
    }

    Trial advance(double time,const FsiFrame* previous,const DynamicState* state) const {
        Vector x=Vector::Zero(trace.directions.size());
        if(previous) x=trace.reduce(state->solid.displacement)+(time-previous->time)*trace.reduce(state->velocity);
        Trial trial=evaluate(time,x,previous,state,nullptr);
        if(!previous && !plan.times.empty()) return trial;
        Vector prior;
        double omega=plan.relaxation;
        std::vector<double> history,relaxations;
        for(Id it=0;it<plan.maxIterations;++it) {
            auto& f=trial.frame;
            history.push_back(f.residual);
            if(f.residual<=plan.absoluteTolerance+plan.tolerance*trial.scale) {
                f.iterations=it+1;
                f.history=std::move(history);
                f.relaxations=std::move(relaxations);
                return trial;
            }
            if(it+1==plan.maxIterations) break;
            if(plan.method=="aitken") {
                if(it) {
                    const Vector change=trial.defect-prior;
                    const double norm=change.squaredNorm();
                    if(norm>0) omega=std::clamp(-omega*prior.dot(change)/norm,1e-4,1.);
                }
                prior=trial.defect;
                x+=omega*trial.defect;
                relaxations.push_back(omega);
                trial=evaluate(time,x,previous,state,&f.flow);
            } else {
                const Vector delta=correction(time,x,previous,state,trial);
                need(delta.allFinite(),"Invalid condensed FSI update.");
                bool accepted=false;
                for(double alpha=1;alpha>=1./128;alpha*=.5) {
                    const Vector candidate=x+alpha*delta;
                    auto next=evaluate(time,candidate,previous,state,&f.flow);
                    if(next.defect.squaredNorm()<trial.defect.squaredNorm()) {
                        trial=std::move(next);
                        x=candidate;
                        relaxations.push_back(alpha);
                        accepted=true;
                        break;
                    }
                }
                need(accepted,"FSI Newton line search failed. Refine the time step or tighten the subsolvers.");
            }
        }
        throw std::runtime_error("FSI interface did not converge. Reduce the time step, tune relaxation or use condensed Newton.");
    }
};

double bytes(const Component& c) {
    return c.mesh.vertices.size()*512.+c.mesh.cells.size()*(sizeof(SpaceElement)+sizeof(DomainElement)+1000.)+
           c.mesh.boundary.size()*180.;
}
FsiResult runFsi(const Component& fluid,const Component& solid,const FsiPlan& p,
                 const FsiFrame* restart,const Check& check) {
    using namespace solid_detail;
    poll(check);
    need(fluid.mesh.dimension==solid.mesh.dimension && (fluid.mesh.dimension==2 || fluid.mesh.dimension==3),
         "Use two planar or two three-dimensional components for FSI.");
    need(!p.solidBoundary.empty() && !p.fluidBoundary.empty(),"Name both FSI patches.");
    need(p.method=="aitken" || p.method=="newton" || p.method=="newton_krylov",
         "Use aitken, newton or newton_krylov for FSI.");
    need(p.relaxation>0 && p.relaxation<=1 && p.tolerance>0 && p.tolerance<1 &&
         p.absoluteTolerance>=0 && std::isfinite(p.absoluteTolerance) && p.maxIterations && p.maxIterations<=500,
         "Invalid FSI relaxation, tolerance or iteration limit.");
    need(p.times.empty() || (p.times.size()>=2 && p.times.size()<=1000 && !p.solid.mixed),
         "Transient FSI requires 2 to 1000 output times and a displacement solid.");
    for(Id i=0;i<p.times.size();++i)
        need(std::isfinite(p.times[i]) && (!i || p.times[i]>p.times[i-1]),"Use increasing finite FSI times.");
    const Id n=std::max<Id>(1,p.times.size());
    need(fluid.mesh.cells.size()<=p.fluid.limits.maxCells && solid.mesh.cells.size()<=p.solid.limits.maxCells &&
         (2*bytes(fluid)+bytes(solid))*n<=std::min(p.fluid.limits.maxBytes,p.solid.limits.maxBytes),
         "FSI mesh or saved history exceeds the memory budget.");
    const Interface trace(fluid,solid,p,check);
    const Coupled solve{fluid,solid,p,trace,check};
    FsiResult result;
    result.frames.reserve(n);
    DynamicState state;
    if(restart) {
        need(!p.times.empty() && restart->time==p.times.front(),"FSI restart must coincide with the first transient time.");
        auto& f=result.frames.emplace_back(*restart);
        auto mesh=restoreMesh(fluid,p.motion,f.mesh.p2Displacement,check);
        need(f.flow.velocity.size()==trace.fluidDofs && f.flow.pressure.size()==mesh.p2.domain.points.size() &&
             f.solid.displacement.size()==trace.lift.size() && f.solidVelocity.size()==trace.lift.size() &&
             f.solidAcceleration.size()==trace.lift.size(),"Invalid FSI restart field sizes.");
        if(!f.mesh.p2.points.empty()) {
            need(f.mesh.p2.points==mesh.p2.points,"The FSI restart mesh changed.");
            f.mesh.component=std::move(mesh.component);
        } else f.mesh=std::move(mesh);
        f.flow.space=f.mesh.p2;
        auto solidSpace=buildSpace(solid,domainSupport(solid,Entity::Region,"",check),p.solid.order,check);
        need(f.solid.space.points.empty() || f.solid.space.points==solidSpace.points,"The FSI solid restart mesh changed.");
        f.solid.space=std::move(solidSpace);
        state.time=f.time; state.solid=f.solid;
        state.velocity=f.solidVelocity; state.acceleration=f.solidAcceleration;
        // For average-acceleration Newmark the old force imbalance has
        // coefficient zero. No hereditary material is used in FSI.
        state.imbalance.resize(trace.lift.size());
    }
    for(Id i=result.frames.size();i<n;++i) {
        auto next=solve.advance(p.times.empty()?0.:p.times[i],i?&result.frames.back():nullptr,i?&state:nullptr);
        state=std::move(next.state);
        auto& frame=result.frames.emplace_back(std::move(next.frame));
        frame.kinetic=state.kinetic;
        if(i+1==n) {
            frame.solid=std::move(state.solid);
            frame.solidVelocity=std::move(state.velocity);
            frame.solidAcceleration=std::move(state.acceleration);
        } else {
            frame.solid=state.solid;
            frame.solidVelocity=state.velocity;
            frame.solidAcceleration=state.acceleration;
        }
    }
    return result;
}
} // namespace

FsiResult solveFsi(const Component& fluid,const Component& solid,const FsiPlan& p,const Check& check) {
    return runFsi(fluid,solid,p,nullptr,check);
}
FsiResult solveFsiFrom(const Component& fluid,const Component& solid,const FsiPlan& p,
                       const FsiFrame& restart,const Check& check) {
    return runFsi(fluid,solid,p,&restart,check);
}
} // namespace penta::mp
