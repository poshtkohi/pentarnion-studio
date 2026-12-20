#include "dynamics_internal.hpp"
#include "penta/interfaces.hpp"

namespace penta::mp {
namespace dynamics_detail {
namespace {
void membrane(const Component& c,const SolidStudy& s,const Space& v,const Check& check,ElasticOperator& op) {
    need(c.mesh.dimension==2 && s.regions.size()==1,
         "A tensioned membrane needs one homogeneous region on a planar mesh.");
    if (!s.regions.front().selection.empty()) {
        const auto& set=selection(c,s.regions.front().selection);
        need(set.entity==Entity::Region && select(c.mesh,set,check).size()==v.elements.size(),
             "The membrane material must cover the entire surface.");
    }
    vectorInput(s.bodyForce,1);
    vectorInput(s.gravity,1);
    for (const auto& bc:s.boundaries) {
        need((bc.type=="fixed" || bc.type=="prescribed" || bc.type=="traction") && bc.axis<=0,
             "Use fixed, prescribed or traction in component 0 for a transverse membrane.");
        vectorInput(bc.value,1);
    }
    // Edge traction is force per length. Remove the planar solid thickness
    // from its integral without changing the integrated nodal force input.
    op.support=supports(c,s,v,check,false);
    op.support.dofs=0;
    for (Id i=0;i<v.points.size();++i) {
        auto& f=op.support.frames[i];
        f.start=op.support.dofs;
        f.nfree=f.nfixed?0:1;
        op.support.dofs+=f.nfree;
        auto& load=op.support.loads[i];
        const Point nodal=s.nodalLoads.empty()?Point{}:s.nodalLoads[i];
        vectorInput(nodal,1);
        load[0]=(load[0]-nodal[0])/v.domain.thickness+nodal[0];
    }
    op.region.resize(v.elements.size(),0);
}

void validateParameters(const Component& c,const DynamicStudy& study) {
    const auto& s=study.solid;
    validateSolid(c,s);
    need(!s.mixed && s.loadSteps==1,
         "Dynamics uses displacement elements and one endpoint load per step.");
    need(s.quadrature==0 || s.quadrature>=2*s.order,
         "Consistent mass requires quadrature degree at least twice the displacement order.");
    need(std::isfinite(study.tension) && study.tension>=0 &&
         std::isfinite(study.massDamping) && study.massDamping>=0 &&
         std::isfinite(study.stiffnessDamping) && study.stiffnessDamping>=0 &&
         study.spectralRadius>=0 && study.spectralRadius<=1,
         "Expected nonnegative tension and damping and a spectral radius in [0,1].");
    need(study.relaxationFraction>=0 && study.relaxationFraction<1 &&
         std::isfinite(study.relaxationTime) && study.relaxationTime>=0 &&
         (study.relaxationFraction==0 || study.relaxationTime>0),
         "Use a relaxation fraction in [0,1) and positive relaxation time for the relaxing spring.");
    for (const auto& r:s.regions) {
        need(std::isfinite(r.density) && r.density>0,"Dynamics requires positive density in every region.");
        if (study.tension || study.relaxationFraction)
            need(!s.freeStrain && !r.freeStrain,"Membranes and relaxing solids require zero free strain.");
    }
    need(!study.tension || !study.relaxationFraction,
         "Stress relaxation is available for small-strain solids only.");
}

void membraneEnergy(const System& m,const Vector& u,SolidSolution& out) {
    const auto& s=m.study.solid;
    const auto& rule=quadrature(2,s.quadrature?s.quadrature:(m.space.edges.empty()?5:7));
    for (Id i=0;i<m.space.elements.size();++i) {
        poll(m.check,i);
        const auto& e=m.space.elements[i];
        double area=0,energy=0;
        for (const auto& node:rule) {
            const auto q=evaluateSpace(e,node.bary);
            const double w=q.measure*node.weight/m.space.domain.thickness;
            Point slope{};
            for (int j=0;j<e.count;++j) add(slope,u[e.nodes[j]],q.gradients[j]);
            energy+=.5*w*m.study.tension*dot(slope,slope);
            area+=w;
        }
        out.energy+=energy;
        out.cellMeasure.push_back(area);
        out.energyDensity.push_back(energy/area);
    }
}
} // namespace

System::System(const Component& c,const DynamicStudy& input,const Check& cancel)
    : study(input),check(cancel),components(study.tension?1:c.mesh.dimension) {
    poll(check);
    validateParameters(c,study);
    const auto& s=study.solid;
    const auto& limits=s.limits;
    space=buildSpace(c,domainSupport(c,Entity::Region,"",check),s.order,check);
    const Id n=space.points.size(),nd=n*components;
    need(nd<=std::min(limits.maxDofs,Id(std::numeric_limits<int>::max())),
         "Dynamic field exceeds the degree-of-freedom budget.");
    Id entries=0;
    for (const auto& e:space.elements) entries+=e.count*e.count;
    storage=2048.*(space.elements.size()+n)+128.*components*components*entries;
    need(entries*components*components<=Id(std::numeric_limits<int>::max()) && storage<=limits.maxBytes,
         "Structural mass, stiffness and integration state exceed the memory budget.");
    if (study.tension) membrane(c,s,space,check,elasticity);
    else elasticity=elasticOperator(c,s,space,check);
    need(!study.relaxationFraction || !elasticity.nonlinear,
         "Standard linear solid relaxation requires small-strain elasticity.");

    const auto& support=elasticity.support;
    force=field(support.loads);
    prescribed=Vector::Zero(nd);
    std::vector<Entry> mapping;
    for (Id i=0;i<n;++i) {
        const auto& frame=support.frames[i];
        for (int k=0;k<components;++k) {
            const Id row=i*components+k;
            prescribed[row]=frame.prescribed[k];
            for (int j=0;j<frame.nfree;++j) if (double v=frame.free[j][k]; v!=0)
                mapping.emplace_back(row,frame.start+j,v);
        }
    }
    lift.resize(nd,support.dofs);
    lift.setFromTriplets(mapping.begin(),mapping.end());
    // The P2 row sums can vanish. Integrate the consistent mass instead of
    // lumping, using the same geometry map as the solid residual.
    std::vector<Entry> inertia,tension;
    inertia.reserve(entries*components);
    if (study.tension) tension.reserve(entries);
    const auto& rule=quadrature(c.mesh.dimension,s.quadrature?s.quadrature:(c.mesh.midpoints.empty()?5:7));
    for (Id row=0;row<space.elements.size();++row) {
        poll(check,row);
        const auto& e=space.elements[row];
        const double rho=s.regions[elasticity.region[row]].density;
        double me[10][10]{},ke[10][10]{};
        for (const auto& node:rule) {
            const auto q=evaluateSpace(e,node.bary);
            const double w=q.measure*node.weight/(study.tension?space.domain.thickness:1);
            for (int i=0;i<e.count;++i) {
                if (study.tension)
                    force[e.nodes[i]]+=w*q.values[i]*(s.bodyForce[0]+rho*s.gravity[0]);
                for (int j=0;j<e.count;++j) {
                    me[i][j]+=w*rho*q.values[i]*q.values[j];
                    if (study.tension) ke[i][j]+=w*study.tension*dot(q.gradients[i],q.gradients[j]);
                }
            }
        }
        for (int i=0;i<e.count;++i) for (int j=0;j<e.count;++j) {
            for (int k=0;k<components;++k)
                inertia.emplace_back(components*e.nodes[i]+k,components*e.nodes[j]+k,me[i][j]);
            if (study.tension) tension.emplace_back(e.nodes[i],e.nodes[j],ke[i][j]);
        }
    }
    mass.resize(nd,nd);
    mass.setFromTriplets(inertia.begin(),inertia.end());
    need(mass.coeffs().allFinite() && (mass.diagonal().array()>0).all(),"Invalid consistent mass matrix.");
    stiffness.resize(nd,nd);
    if (study.tension) stiffness.setFromTriplets(tension.begin(),tension.end());
    else if (!elasticity.nonlinear || study.stiffnessDamping) {
        // Rayleigh damping always uses the undeformed reference tangent.
        const Vector reference=elasticity.evaluate(Vector::Zero(nd),&stiffness,nullptr);
        if (!elasticity.nonlinear) force=-reference;
    }
    need(force.allFinite() && stiffness.coeffs().allFinite(),"Nonfinite dynamic load or stiffness.");
    damping.resize(nd,nd);
    if (study.massDamping) damping=study.massDamping*mass;
    if (study.stiffnessDamping) damping+=study.stiffnessDamping*stiffness;
    need(damping.coeffs().allFinite(),"Nonfinite damping operator.");
    poll(check);
}

Vector System::field(const std::vector<Point>& values) const {
    need(values.size()==space.points.size(),"Dynamic field must have one vector per displacement node.");
    Vector result(values.size()*components);
    for (Id i=0;i<values.size();++i) {
        vectorInput(values[i],components);
        for (int k=0;k<components;++k) result[i*components+k]=values[i][k];
    }
    return result;
}
std::vector<Point> System::points(const Vector& v) const {
    need(v.allFinite() && v.size()==mass.rows(),"Invalid dynamic solution field.");
    std::vector<Point> result(space.points.size());
    for (Id i=0;i<result.size();++i) for (int k=0;k<components;++k)
        result[i][k]=v[i*components+k];
    return result;
}
Matrix System::reduce(const Matrix& a) const {
    return lift.transpose()*(a*lift);
}
Vector System::elastic(const Vector& u,const Vector& relaxed,Matrix* tangent) const {
    if (elasticity.nonlinear) return elasticity.evaluate(u,tangent,nullptr);
    if (tangent) *tangent=stiffness;
    return stiffness*(u-study.relaxationFraction*relaxed)-force;
}

DynamicState System::snapshot(const Vector& u,const Vector& v,const Vector& a,const Vector& relaxed) const {
    DynamicState result;
    auto& out=result.solid;
    Vector internal;
    if (study.tension) {
        internal=stiffness*u-force;
        out.displacement=points(u);
        membraneEnergy(*this,u,out);
    } else {
        internal=elasticity.evaluate(u,nullptr,&out);
        const double g=study.relaxationFraction;
        if (g) {
            // Equilibrium and Maxwell springs have different stored energies.
            // Superpose stresses, retaining the actual total kinematic strain.
            SolidSolution branch;
            const Vector offset=elasticity.evaluate(u-relaxed,nullptr,&branch);
            internal=(1-g)*internal+g*offset;
            out.energy=(1-g)*out.energy+g*branch.energy;
            for (Id i=0;i<out.stress.size();++i) {
                out.energyDensity[i]=(1-g)*out.energyDensity[i]+g*branch.energyDensity[i];
                for (int k=0;k<9;++k)
                    out.stress[i][k]=(1-g)*out.stress[i][k]+g*branch.stress[i][k];
            }
        }
    }
    const Vector imbalance=internal+damping*v;
    const Vector residual=imbalance+mass*a;
    result.velocity=points(v);
    result.acceleration=points(a);
    result.imbalance=points(imbalance);
    if (study.relaxationFraction) result.relaxed=points(relaxed);
    result.kinetic=.5*v.dot(mass*v);
    need(std::isfinite(out.energy) && std::isfinite(result.kinetic),"Dynamic energy overflow.");
    out.reactions=points(residual-lift*(lift.transpose()*residual));
    if (study.tension) out.applied={};
    for (Id i=0;i<space.points.size();++i) {
        Point position=space.points[i];
        if (elasticity.nonlinear) add(position,1,out.displacement[i]);
        add(out.reaction,1,out.reactions[i]);
        if (study.tension) out.applied[0]+=force[i];
        const Point momentForce=study.tension?Point{0,0,out.reactions[i][0]}:out.reactions[i];
        add(out.moment,1,cross(position,momentForce));
    }
    out.space=space;
    poll(check);
    return result;
}

namespace {
Vector consistentField(const System& system,const std::vector<Point>& values,bool displacement) {
    const Vector v=system.field(values);
    const Matrix& p=system.lift;
    Vector diff=v;
    if (displacement) diff-=system.prescribed;
    Vector projected=p*(p.transpose()*diff);
    if (displacement) projected+=system.prescribed;
    need((projected-v).norm()<=1e-10*std::max(1.,v.norm()),
         "Dynamic field violates an essential support. Keep prescribed values constant during a study.");
    return projected;
}

// Integrate z'=(u-z)/tau exactly for a linear ramp between endpoints.
// Use the small-argument expansion to avoid cancellation when dt << tau.
struct Relaxation {
    Vector history;
    double slope=0;
    Relaxation(const System& sys,const DynamicState& s,const Vector& u,double dt)
        : history(Vector::Zero(u.size())) {
        if (!sys.study.relaxationFraction) return;
        const double r=dt/sys.study.relaxationTime;
        const double decay=std::exp(-r),gain=-std::expm1(-r);
        slope=r<1e-4 ? r*(.5-r*(1./6-r/24)) : 1-gain/r;
        history=decay*sys.field(s.relaxed)+(gain-slope)*u;
    }
};
} // namespace
} // namespace dynamics_detail

DynamicState initialDynamics(const Component& c,const DynamicStudy& study,const Check& check) {
    using namespace dynamics_detail;
    System m(c,study,check);
    const Vector zero=Vector::Zero(m.mass.rows());
    const Vector u=study.displacement.empty()?m.prescribed:consistentField(m,study.displacement,true);
    const Vector v=study.velocity.empty()?zero:consistentField(m,study.velocity,false);
    const Vector rhs=-(m.lift.transpose()*(m.elastic(u,zero,nullptr)+m.damping*v));
    Vector a=zero;
    Id steps=0;
    if (rhs.squaredNorm()>0) {
        auto mass=m.reduce(m.mass);
        a=m.lift*solveBlock(mass,rhs,{},study.solid,steps,check);
    }
    auto out=m.snapshot(u,v,a,zero);
    out.solid.linearIterations=steps;
    out.solid.residual=(m.lift.transpose()*(m.mass*a)-rhs).norm();
    return out;
}

DynamicState stepDynamics(const Component& c,const DynamicStudy& study,const DynamicState& previous,
                          double dt,const Check& check) {
    using namespace dynamics_detail;
    const double time=previous.time+dt;
    need(std::isfinite(time) && dt>0 && time>previous.time && std::isfinite(dt*dt) && dt*dt>0,
         "Use a positive representable structural time increment.");
    System m(c,study,check);
    const auto& old=previous.solid;
    need(old.space.order==m.space.order && old.space.points==m.space.points &&
         old.space.elements.size()==m.space.elements.size(),"Dynamic state belongs to a different mesh.");
    for (Id i=0;i<m.space.elements.size();++i)
        need(old.space.elements[i].nodes==m.space.elements[i].nodes,"The dynamic mesh connectivity changed.");
    const Vector u0=consistentField(m,old.displacement,true);
    const Vector v0=consistentField(m,previous.velocity,false);
    const Vector a0=consistentField(m,previous.acceleration,false);
    const Vector prior=m.field(previous.imbalance);
    const Relaxation z(m,previous,u0,dt);

    // Endpoint-force generalized alpha. At rho=1 use the equivalent average
    // acceleration Newmark equations directly, avoiding history round-off.
    const double rho=study.spectralRadius;
    const double am=rho==1?0:(2*rho-1)/(1+rho),af=rho==1?0:rho/(1+rho);
    const double gamma=.5-am+af,beta=.25*(1-am+af)*(1-am+af);
    const double du=beta*dt*dt,dv=gamma*dt;
    const Vector predU=u0+dt*v0+(.5-beta)*dt*dt*a0;
    const Vector predV=v0+(1-gamma)*dt*a0;
    const Vector history=am*(m.mass*a0)+af*prior;
    const Matrix inertia=(1-am)*m.mass+((1-af)*dv)*m.damping;
    const double multiplier=(1-af)*du*(1-study.relaxationFraction*z.slope);
    const Matrix& p=m.lift;
    const auto& options=study.solid;
    // Use acceleration as the Newton unknown. Displacement differences divided
    // by dt^2 can lose precision in stiff systems and coupled substeps.
    auto residual=[&](const Vector& a,Matrix* tangent) -> Vector {
        const Vector u=predU+du*a;
        const Vector f=m.elastic(u,z.history+z.slope*u,tangent);
        const Vector r=p.transpose()*(inertia*a+history+(1-af)*(m.damping*predV+f));
        need(r.allFinite(),"Nonfinite structural time residual.");
        return r;
    };
    Vector a=Vector::Zero(u0.size());
    Matrix tangent;
    Vector r=residual(a,&tangent);
    const double scale=std::max({r.norm(),(p.transpose()*m.force).norm(),
                                 (p.transpose()*(m.mass*a0)).norm()});
    need(std::isfinite(scale),"Dynamic force scale overflow.");
    // A held affine extension can have zero net force at every free node.
    // Include the rounding floor of K*u when internal terms cancel there.
    const double floor=32*std::numeric_limits<double>::epsilon()*
                       (tangent.cwiseAbs()*predU.cwiseAbs()).norm();
    need(std::isfinite(floor),"Dynamic stiffness scale overflow.");
    const double target=std::max(options.tolerance*scale,floor);
    std::vector<double> errors;
    Id steps=0;
    for (;;) {
        poll(check);
        const double err=r.norm();
        errors.push_back(err);
        if (err<=target) break;
        need(errors.size()<=options.maxNewton,
             "Structural time step did not converge. Reduce the time increment.");
        Matrix effective=m.reduce(inertia+multiplier*tangent);
        const Vector correction=p*solveBlock(effective,-r,{},options,steps,check);
        bool accepted=false;
        for (double factor=1;factor>=1./4096;factor*=.5) {
            poll(check);
            const Vector trial=a+factor*correction;
            Vector test;
            try { test=residual(trial,nullptr); }
            catch (const std::domain_error&) { continue; }
            if (test.norm()>target && test.norm()>(1-.0001*factor)*err) continue;
            a=trial;
            r=std::move(test);
            accepted=true;
            break;
        }
        need(accepted,"Structural Newton line search failed. Reduce the time increment.");
        if (m.elasticity.nonlinear && r.norm()>target) r=residual(a,&tangent);
    }
    const Vector u=predU+du*a;
    auto out=m.snapshot(u,predV+dv*a,a,z.history+z.slope*u);
    out.time=time;
    out.solid.iterations=errors.size()-1;
    out.solid.linearIterations=steps;
    out.solid.residual=errors.back();
    out.solid.history=std::move(errors);
    return out;
}
} // namespace penta::mp
