#include "flow_internal.hpp"
#include "flow_linear.hpp"
#include <numeric>

namespace penta::mp {
namespace flow_detail {
using solid_detail::Vector;
using solid_detail::Matrix;
using solid_detail::Entry;

struct Nodal {
    std::vector<Point> u;
    std::vector<double> p;
};
Vector project(const System& s,std::span<const Point> u,std::span<const double> p) {
    need((u.empty() || u.size()==s.frames.size()) && (p.empty() || p.size()==s.pressureColumns.size()),
         "Use one velocity per P2 node and one pressure per corner.");
    Vector state=Vector::Zero(s.n);
    for(Id i=0;i<u.size();++i) {
        validate(u[i],s.dim);
        const auto& f=s.frames[i];
        for(int k=0;k<f.nfree;++k) state[f.first+k]=dot(f.free[k],u[i]);
    }
    for(Id i=0;i<p.size();++i) {
        need(std::isfinite(p[i]),"Nonfinite initial pressure.");
        state[s.pressureColumns[i]]=p[i];
    }
    if(!p.empty() && !s.gauges.empty()) {
        std::vector<double> shift(s.groups);
        for(Id i=0;i<p.size();++i) if(std::binary_search(s.gauges.begin(),s.gauges.end(),s.pressureColumns[i]))
            shift[s.components[i]]=p[i];
        for(Id i=0;i<p.size();++i) state[s.pressureColumns[i]]=p[i]-shift[s.components[i]];
    }
    return state;
}
Nodal expand(const System& s,const Vector& state) {
    Nodal x;
    x.u.resize(s.frames.size()); x.p.resize(s.pressureColumns.size());
    for(Id i=0;i<x.u.size();++i) {
        const auto& f=s.frames[i];
        x.u[i]=f.value;
        for(int k=0;k<f.nfree;++k) add(x.u[i],state[f.first+k],f.free[k]);
    }
    for(Id i=0;i<x.p.size();++i) x.p[i]=state[s.pressureColumns[i]];
    return x;
}
struct Assembly {
    Matrix tangent;
    Vector residual,mass,scales;
    double floor=0;
};
// A local vector basis is a scalar P2 function times a free direction.
// Its global column may coincide with another column on a periodic edge.
struct Shape {
    Id global=0;
    int node=0;
    Point axis{},grad{},advected{};
    double value=0,div=0,shear=0,rate=0;
};
double contract(const Point& a,const Tensor& m,const Point& b) {
    return a[0]*(m[0]*b[0]+m[1]*b[1]+m[2]*b[2])+
           a[1]*(m[3]*b[0]+m[4]*b[1]+m[5]*b[2])+
           a[2]*(m[6]*b[0]+m[7]*b[1]+m[8]*b[2]);
}
Assembly assemble(const System& s,const FlowStudy& study,const FlowStep& step,const Nodal& x,
                  double convection,bool jacobian,const EmitForceEntry& force,const Check& check) {
    Assembly out;
    out.residual=Vector::Zero(s.n);
    const int d=s.dim;
    const bool newton=study.method=="newton";
    std::vector<Entry> entries;
    Vector reference;
    if(jacobian) {
        Id maxEntries=0;
        for(const auto& e:s.volume.elements) {
            Id n=0;
            for(int j=0;j<e.count;++j) n+=s.frames[e.nodes[j]].nfree;
            maxEntries+=n*(n+2*(d+1));
        }
        const Id bytes=std::min<Id>(study.limits.maxBytes,512U*1024*1024);
        need(maxEntries*56+s.n*672+s.volume.elements.size()*2000+s.surface.elements.size()*1700<bytes,
             "Flow Jacobian exceeds the sparse assembly work budget. Use a coarser grid.");
        entries.reserve(maxEntries);
        out.mass=Vector::Zero(s.n-s.nv);
        reference=Vector::Zero(s.n);
    }
    for(Id i=0;i<s.frames.size();++i) {
        const auto& f=s.frames[i];
        for(int k=0;k<f.nfree;++k) {
            const double load=dot(s.loads[i],f.free[k]);
            out.residual[f.first+k]-=load;
            if(jacobian) reference[f.first+k]+=std::abs(load);
        }
    }
    for(Id cell=0;cell<s.volume.elements.size();++cell) {
        poll(check,cell);
        const auto& e=s.volume.elements[cell];
        auto& r=study.regions[s.material[cell]];
        const double rho=r.density;
        const double h2=std::pow(e.measure/e.geometry.thickness,2./d);
        Shape modes[30];
        int count=0;
        for(int j=0;j<e.count;++j) {
            const auto& frame=s.frames[e.nodes[j]];
            for(int k=0;k<frame.nfree;++k) modes[count++]={frame.first+k,j,frame.free[k]};
        }
        double stiffness[30][30]{},constraint[30][4]{};
        for(const auto& qp:quadrature(d,s.degree)) {
            const auto& b=qp.bary;
            const auto q=evaluateSpace(e,b);
            const double w=q.measure*qp.weight;
            const Sample v(e,b,q,x.u,x.p);
            const auto [mu,derivative]=viscosity(r,v.shear2,q.point,step.time);
            // At fixed reference coordinates the advector is u-w. Even
            // transient Stokes requires the kinematic correction -w.grad(u).
            Point net{},advector{};
            add(advector,convection,v.velocity);
            double absSpeed=0;
            for(int i=0;i<e.count;++i) {
                const auto j=e.nodes[i];
                for(int k=0;k<d;++k) absSpeed=std::max(absSpeed,std::abs(x.u[j][k]));
                if(!step.meshVelocity.empty()) add(advector,-q.values[i],step.meshVelocity[j]);
                if(step.bdf[0]) {
                    Point a=x.u[j];
                    for(int k=0;k<d;++k) a[k]=step.bdf[0]*(a[k]-step.previous[j][k]);
                    if(step.bdf[2]) for(int k=0;k<d;++k)
                        a[k]+=step.bdf[2]*(step.older[j][k]-step.previous[j][k]);
                    add(net,rho*q.values[i],a);
                }
            }
            for(int j=0;j<d;++j) for(int k=0;k<d;++k)
                net[j]+=rho*v.gradient[3*j+k]*advector[k];
            add(net,-1,study.bodyForce);
            if(study.extraForce) {
                auto extra=study.extraForce(cell,b,q.point,step.time);
                validate(extra,d);
                add(net,-1,extra);
            }
            // Mixed pressure is positive in compression. The pressure test
            // is -div(u) so both saddle point couplings have identical sign.
            for(int l=0;l<=d;++l) {
                const Id row=s.pressureColumns[e.nodes[l]];
                out.residual[row]-=w*b[l]*v.divergence;
                if(jacobian) {
                    out.mass[row-s.nv]+=w*b[l]*b[l]/(mu+study.gradDiv+rho*step.bdf[0]*h2/12);
                    reference[row]+=w*b[l]*absSpeed/std::sqrt(h2);
                }
            }
            for(int i=0;i<count;++i) {
                auto& a=modes[i];
                a.value=q.values[a.node];
                a.grad=q.gradients[a.node];
                a.div=dot(a.axis,a.grad);
                a.shear=contract(a.axis,v.twiceStrain,a.grad);
                const double momentum=a.value*dot(a.axis,net);
                out.residual[a.global]+=w*(momentum+mu*a.shear+(study.gradDiv*v.divergence-v.pressure)*a.div);
                if(force) {
                    Point derivativeForce{};
                    add(derivativeForce,-w*a.value,a.axis);
                    force(a.global,cell,b,q.point,derivativeForce);
                }
                if(!jacobian) continue;
                a.rate=rho*(step.bdf[0]*a.value+dot(advector,a.grad));
                if(newton && convection) for(int j=0;j<d;++j)
                    a.advected[j]=convection*rho*a.value*contract(axis(j),v.gradient,a.axis);
                const double gradNorm=std::sqrt(dot(a.grad,a.grad));
                reference[a.global]+=w*(std::abs(momentum)+gradNorm*(std::abs(v.pressure)+
                    (mu+study.gradDiv)*gradNorm*absSpeed)+rho*step.bdf[0]*absSpeed*std::abs(a.value));
                for(int j=0;j<=d;++j) constraint[i][j]-=w*a.div*b[j];
            }
            if(!jacobian) continue;
            // Differentiate g^2=(grad u + grad u^T):(grad u + grad u^T)/2.
            // Its directional derivative is 2 * test axis . A . grad N.
            for(int i=0;i<count;++i) {
                const auto& a=modes[i];
                for(int j=0;j<count;++j) {
                    const auto& z=modes[j];
                    const double viscous=mu*(dot(a.axis,z.axis)*dot(a.grad,z.grad)+dot(a.axis,z.grad)*dot(z.axis,a.grad));
                    double val=viscous+study.gradDiv*a.div*z.div+a.value*z.rate*dot(a.axis,z.axis);
                    if(newton) val+=2*derivative*a.shear*z.shear+a.value*dot(a.axis,z.advected);
                    stiffness[i][j]+=w*val;
                }
            }
        }
        if(!jacobian) continue;
        for(int i=0;i<count;++i) {
            const auto row=modes[i].global;
            for(int j=0;j<count;++j) if(stiffness[i][j]!=0)
                entries.emplace_back(row,modes[j].global,stiffness[i][j]);
            for(int j=0;j<=d;++j) if(constraint[i][j]!=0) {
                const Id p=s.pressureColumns[e.nodes[j]];
                entries.emplace_back(row,p,constraint[i][j]);
                entries.emplace_back(p,row,constraint[i][j]);
            }
        }
    }
    need(out.residual.allFinite(),"Nonfinite flow equations.");
    for(Id i:s.gauges) out.residual[i]=0;
    if(!jacobian) return out;
    auto& a=out.tangent;
    a.resize(s.n,s.n);
    a.setFromTriplets(entries.begin(),entries.end());
    if(!s.gauges.empty()) {
        std::vector<bool> pin(s.n);
        for (Id i:s.gauges) pin[i]=true;
        for(int k=0;k<a.cols();++k) for(Matrix::InnerIterator v(a,k);v;++v)
            if(pin[k] || pin[v.row()]) v.valueRef()=0;
        for(Id i:s.gauges) a.coeffRef(i,i)=1;
        a.makeCompressed();
    }
    out.scales.resize(s.n);
    for(Id i=0;i<s.n;++i) {
        double scale=i<s.nv?std::abs(a.coeff(i,i)):out.mass[i-s.nv];
        if(scale==0 && i<s.nv) scale=a.col(i).norm();
        need(std::isfinite(scale) && scale>0,"Degenerate fluid pressure or velocity basis.");
        out.scales[i]=1/std::sqrt(scale);
    }
    out.floor=128*std::numeric_limits<double>::epsilon()*reference.cwiseProduct(out.scales).norm();
    need(std::isfinite(out.floor) && a.coeffs().allFinite(),"Nonfinite flow tangent.");
    return out;
}
Vector increment(Assembly& a,const FlowStudy& study,Id& iterations,const Check& check) {
    // Reuse the shared velocity-block/pressure-mass scaling. The convective
    // Jacobian is nonsymmetric, so the iterative path always uses GMRES.
    SolidStudy policy;
    policy.solver=study.solver;
    policy.limits=study.limits;
    policy.limits.maxBytes=std::min<Id>(policy.limits.maxBytes,512U*1024*1024);
    policy.tolerance=study.tolerance;
    if(policy.solver=="auto")
        policy.solver=a.tangent.rows()<=6000 && Id(a.tangent.nonZeros())<=policy.limits.maxBytes/256?"direct":"gmres";
    return solveFlowBlock(a.tangent,-a.residual,a.mass,policy,iterations,check);
}
FlowSolution run(const Component& c,const FlowStudy& study,const FlowStep& step,
                 std::span<const Point> u,std::span<const double> p,bool solve,const Check& check) {
    auto s=prepare(c,study,step,check,solve);
    Vector state=project(s,u,p);
    Nodal x=expand(s,state);
    FlowSolution out;
    if(solve) {
        const Id count=study.stokes?1:study.continuation;
        double initial=0;
        for(Id k=1;k<=count;++k) {
            const double convection=study.stokes?0.:double(k)/count;
            for(Id iter=0;;++iter) {
                poll(check);
                auto a=assemble(s,study,step,x,convection,true,{},check);
                const double norm=a.residual.cwiseProduct(a.scales).norm();
                need(std::isfinite(norm),"Nonfinite flow residual.");
                if(!iter) initial=std::max(initial,norm);
                // Use the maximum starting norm over the continuation path,
                // accounting for finite-precision cancellation on an exact restart.
                const double scale=std::max(initial,a.floor/study.tolerance);
                out.residual=scale>0 ? norm/scale:0;
                out.history.push_back(out.residual);
                if(norm<=std::max(a.floor,study.tolerance*initial)) break;
                need(iter<study.maxNewton,"Flow iteration limit. Reduce the step, refine the mesh or increase continuation.");
                Vector delta=increment(a,study,out.linearIterations,check);
                double fraction=1;
                for(;;fraction*=.5) {
                    Vector trial=state+fraction*delta;
                    Nodal tx=expand(s,trial);
                    // The line search uses the current scaling for both
                    // norms. Convergence is rechecked with a fresh tangent.
                    const double error=assemble(s,study,step,tx,convection,false,{},check)
                                           .residual.cwiseProduct(a.scales).norm();
                    if(error<=(1-1e-4*fraction)*norm || error<=a.floor) {
                        state.swap(trial);
                        x=std::move(tx);
                        break;
                    }
                    need(fraction>1./1024,"Flow damping failed. Check the mesh, iteration method and continuation.");
                }
                ++out.iterations;
            }
        }
    }
    out.velocity=std::move(x.u);
    out.pressure=std::move(x.p);
    results(std::move(s),study,step,out,check);
    return out;
}
} // namespace flow_detail

FlowSolution solveFlow(const Component& c,const FlowStudy& study,const FlowStep& step,
    std::span<const Point> u,std::span<const double> p,const Check& check) {
    return flow_detail::run(c,study,step,u,p,true,check);
}
FlowSolution evaluateFlow(const Component& c,const FlowStudy& study,const FlowStep& step,
    std::span<const Point> u,std::span<const double> p,const Check& check) {
    if(u.empty() || p.empty()) throw std::invalid_argument("Supply nodal velocity and pressure for flow postprocessing.");
    return flow_detail::run(c,study,step,u,p,false,check);
}
FlowLinearization linearizeFlow(const Component& c,const FlowStudy& study,const FlowStep& step,
    std::span<const Point> u,std::span<const double> p,const EmitFlowEntry& tangent,
    const EmitForceEntry& force,const Check& check) {
    using namespace flow_detail;
    auto s=prepare(c,study,step,check);
    Vector state=project(s,u,p);
    Nodal x=expand(s,state);
    auto a=assemble(s,study,step,x,study.stokes?0.:1.,true,force,check);
    if(tangent) for(int k=0;k<a.tangent.cols();++k) {
        poll(check,k);
        for(Matrix::InnerIterator v(a.tangent,k);v;++v) if(v.value()!=0)
            tangent(v.row(),k,v.value());
    }
    FlowLinearization out;
    out.state.assign(state.data(),state.data()+state.size());
    out.residual.assign(a.residual.data(),a.residual.data()+a.residual.size());
    out.pressureColumns=std::move(s.pressureColumns);
    out.gauges=std::move(s.gauges);
    out.velocityDofs=s.nv;
    out.pressureMass.assign(a.mass.data(),a.mass.data()+a.mass.size());
    for(Id j=0;j<s.frames.size();++j) {
        const auto& f=s.frames[j];
        for(int k=0;k<f.nfree;++k) out.directions.push_back({j,f.first+k,f.free[k]});
    }
    out.velocity=std::move(x.u);
    out.pressure=std::move(x.p);
    out.space=std::move(s.volume);
    return out;
}
} // namespace penta::mp
