#include "elasticity_internal.hpp"
#include "penta/interfaces.hpp"
#include "penta/solid_linearization.hpp"
#include <numeric>

namespace penta::mp {
namespace solid_detail {
void validateSolid(const Component& c,const SolidStudy& s) {
    const int d=c.mesh.dimension;
    need(d==2 || d==3,"Solid mechanics requires a planar or three-dimensional mesh.");
    need(s.mode.empty() || (d==2 ? s.mode=="plane_stress" || s.mode=="plane_strain" : s.mode=="3d"),
         "Use plane_stress or plane_strain in 2D and 3d in 3D.");
    need(s.order==1 || s.order==2,"Solid displacement order must be 1 or 2.");
    need(!s.mixed || (s.mode!="plane_stress" && s.order==2),
         "Taylor-Hood displacement-pressure requires P2 displacement and plane strain or 3D.");
    need(s.solver=="auto" || s.solver=="direct" || s.solver=="minres" || s.solver=="gmres",
         "Expected solid solver auto, direct, minres or gmres.");
    need(!s.regions.empty(),"Assign a solid material to every cell.");
    need(s.quadrature==0 || (s.quadrature>=2 && s.quadrature<=12),
         "Use automatic quadrature (0) or a degree from 2 to 12 for solids.");
    const auto& limits=s.limits;
    need(s.tolerance>0 && s.tolerance<1 && limits.tolerance>0 && limits.tolerance<1 &&
         s.loadSteps>0 && s.maxNewton>0 && s.maxNewton<1000000 && s.loadSteps<1000000 &&
         limits.maxIterations>0 && limits.maxIterations<=10000000,"Invalid solid iteration options.");
    need(!c.mesh.cells.empty() && c.mesh.cells.size()<=limits.maxCells &&
         c.mesh.cells.size()<=limits.maxBytes/1024 && c.mesh.vertices.size()<=limits.maxDofs/Id(d),
         "Solid mesh exceeds the cell, displacement or work budget.");
    need(s.loadSteps<=limits.maxBytes/(16*(s.maxNewton+1)),"Solid iteration history exceeds the work budget.");
    vectorInput(s.bodyForce,d);
    vectorInput(s.gravity,d);
}
namespace {
struct ModelData {
    const SolidStudy& study;
    const Space& space;
    const Check& check;
    Support support;
    std::vector<SolidLaw> laws;
    std::vector<Id> region;
    std::vector<double> extension;
    Id dofs=0, entries=0;
    double elasticScale=0;
    const std::vector<QuadraturePoint>& rule;
    bool finite() const {return laws.front().finiteStrain();}
    ModelData(const Component& c,const SolidStudy& s,const Space& v,const Check& cancel,Support* dynamic=nullptr)
        : study(s),space(v),check(cancel),
          region(v.elements.size(),noDomainIndex),
          rule(quadrature(c.mesh.dimension,s.quadrature?s.quadrature:(c.mesh.midpoints.empty()?5:7))) {
        const auto d=c.mesh.dimension;
        const auto n=v.points.size();
        const Id np=s.mixed?v.domain.points.size():0;
        const auto& lim=s.limits;
        need(n<=std::min(lim.maxDofs,Id(std::numeric_limits<int>::max()))/d &&
             n*d+np<=std::min(lim.maxDofs,Id(std::numeric_limits<int>::max())),
             "Solid displacement and pressure exceed the degree-of-freedom limit.");
        const double storage=1024.*v.elements.size()+768.*n+16.*s.loadSteps*(s.maxNewton+1)+
                             (s.freeStrain?8.*v.elements.size()*rule.size():0);
        need(storage<=lim.maxBytes,"Solid mesh and state exceed the work budget.");
        for (Id i=0;i<s.regions.size();++i) {
            poll(check);
            const auto& spec=s.regions[i];
            need(std::isfinite(spec.density) && spec.density>=0 && std::isfinite(spec.freeStrain),
                 "Solid density must be nonnegative and free strain finite.");
            if (dot(s.gravity,s.gravity)>0) need(spec.density>0,"Gravity requires a positive mass density.");
            laws.emplace_back(spec.material,s.mixed,s.mode=="plane_stress");
            need(laws.back().finiteStrain()==finite(),"Use the same strain convention in all bonded regions.");
            if (spec.selection.empty()) {
                need(s.regions.size()==1,"An entire-body material cannot overlap a second solid material.");
                std::fill(region.begin(),region.end(),0);
            } else {
                const auto& set=selection(c,spec.selection);
                need(set.entity==Entity::Region,"A solid material requires a volume selection.");
                const auto rows=select(c.mesh,set,check);
                need(!rows.empty(),"Empty solid material selection.");
                for (Id cell:rows) {
                    auto& index=region.at(v.domain.elementOf.at(cell));
                    need(index==noDomainIndex,"Overlapping solid material selections.");
                    index=i;
                }
            }
        }
        support=supports(c,s,v,check,!dynamic);
        if (dynamic) {
            // Retain constraint directions for the caller, but assemble in the
            // complete physical basis. The mass term removes rigid null modes.
            dynamic->frames=std::move(support.frames);
            dynamic->dofs=support.dofs;
            support.frames.resize(n);
            support.dofs=0;
            for (auto& f:support.frames) {
                f.start=support.dofs;
                f.nfree=d;
                for (int k=0;k<d;++k) f.free[k][k]=1;
                support.dofs+=d;
            }
        }
        dofs=support.dofs+np;
        if (s.freeStrain) extension.reserve(v.elements.size()*rule.size());
        for (Id row=0;row<v.elements.size();++row) {
            poll(check,row);
            const auto& e=v.elements[row];
            const auto r=region[row];
            need(r!=noDomainIndex,"A cell has no solid material.");
            const auto& spec=s.regions[r];
            elasticScale+=e.measure*laws[r].shear();
            Id count=s.mixed?d+1:0;
            for (int j=0;j<e.count;++j) count+=support.frames[e.nodes[j]].nfree;
            entries+=count*count;
            Point force=s.bodyForce;
            add(force,spec.density,s.gravity);
            if (s.freeStrain || force!=Point{}) for (const auto& node:rule) {
                auto q=evaluateSpace(e,node.bary);
                if (s.freeStrain) {
                    const double extra=s.freeStrain(v.domain.elements[row].parent,node.bary,q.point);
                    need(std::isfinite(extra),"A coupled solid expansion field is not finite.");
                    extension.push_back(extra);
                }
                for (int j=0;j<e.count;++j)
                    add(support.loads[e.nodes[j]],q.values[j]*q.measure*node.weight,force);
            }
        }
        need(entries<=Id(std::numeric_limits<int>::max()) && storage+48.*entries<=lim.maxBytes,
             "Solid sparse assembly exceeds the work budget. Reduce mesh size or raise the memory limit.");
    }
};

void validateDeformation(const SpaceElement& e,const std::vector<Point>& displacement) {
    auto g=e.geometry;
    const int d=g.dim;
    g.order=std::max(e.order,g.order);
    for (int i=0;i<=d;++i) add(g.nodes[i],1,displacement[e.nodes[i]]);
    if (g.order==2) {
        int edge=d+1;
        for (int i=0;i<=d;++i) for (int j=i+1;j<=d;++j,++edge) {
            if (e.order==2) add(g.nodes[edge],1,displacement[e.nodes[edge]]);
            else {
                add(g.nodes[edge],.5,displacement[e.nodes[i]]);
                add(g.nodes[edge],.5,displacement[e.nodes[j]]);
            }
        }
    }
    try {validateGeometry(g);}
    catch (const std::invalid_argument&) {
        throw std::domain_error("Folded or degenerate deformed solid element. Reduce the load increment.");
    }
}
struct Form {
    Matrix tangent;
    Vector residual,mass;
};
struct LocalBlock {
    // Ten displacement nodes with three coordinates, plus four pressures.
    double stiffness[34][34]{};
    std::array<Id,34> index{};
    std::array<int,30> node{};
    std::array<Point,30> direction{};
    int nu=0,np=0;
    LocalBlock(const ModelData& m,const SpaceElement& e) {
        for (int i=0;i<e.count;++i) {
            const auto& f=m.support.frames[e.nodes[i]];
            for (int j=0;j<f.nfree;++j) {
                node[nu]=i;
                direction[nu]=f.free[j];
                index[nu++]=f.start+j;
            }
        }
        if (m.study.mixed) {
            np=e.geometry.dim+1;
            for (int i=0;i<np;++i) index[nu+i]=m.support.dofs+e.nodes[i];
        }
    }
    void accumulate(const BasisPoint& q,const Bary& b,const MaterialPoint& p,double weight,int d) {
        // B maps increments in the free local frame to grad u. Contract
        // B^T (dP/d grad u) B and the two work-conjugate pressure blocks.
        Tensor B[30]{};
        for (int i=0;i<nu;++i) {
            for (int a=0;a<d;++a) for (int k=0;k<d;++k)
                B[i][3*a+k]=direction[i][a]*q.gradients[node[i]][k];
            Tensor CBi{};
            for (int a=0;a<9;++a) for (int j=0;j<9;++j) CBi[a]+=p.tangent[9*a+j]*B[i][j];
            for (int j=0;j<=i;++j)
                stiffness[i][j]+=weight*std::inner_product(CBi.begin(),CBi.end(),B[j].begin(),0.);
            if (np) {
                const double v=weight*std::inner_product(B[i].begin(),B[i].end(),p.dPdp.begin(),0.);
                for (int j=0;j<np;++j) stiffness[nu+j][i]+=v*b[j];
            }
        }
        for (int i=0;i<np;++i) for (int j=0;j<=i;++j)
            stiffness[nu+i][nu+j]+=weight*b[i]*b[j]*p.dRdp;
    }
    void scatter(std::vector<Entry>& matrix) const {
        for (int i=0;i<nu+np;++i) for (int j=0;j<=i;++j) if (const double a=stiffness[i][j];a!=0) {
            need(std::isfinite(a),"Solid tangent overflow.");
            matrix.emplace_back(index[i],index[j],a);
            if (i!=j) matrix.emplace_back(index[j],index[i],a);
        }
    }
};

Form assemble(const ModelData& m,const Vector& state,double factor,bool build,SolidSolution* out=nullptr,
              const EmitExpansionEntry& expansion={}) {
    const auto& v=m.space;
    const auto& supp=m.support;
    const int d=v.domain.dimension;
    const Id n=v.points.size(),nu=supp.dofs;
    std::vector<Point> u(n),force(n);
    Form form;
    form.residual=Vector::Zero(m.dofs);
    form.mass=Vector::Zero(m.dofs-nu);
    for (Id i=0;i<n;++i) {
        const auto& f=supp.frames[i];
        add(u[i],factor,f.prescribed);
        for (int j=0;j<f.nfree;++j) add(u[i],state[f.start+j],f.free[j]);
        add(force[i],-factor,supp.loads[i]);
    }
    std::vector<Entry> matrix;
    if (build) matrix.reserve(m.entries);
    for (Id row=0;row<v.elements.size();++row) {
        poll(m.check,row);
        const auto& e=v.elements[row];
        const auto& law=m.laws[m.region[row]];
        const double uniform=m.study.regions[m.region[row]].freeStrain;
        if (m.finite()) validateDeformation(e,u);
        LocalBlock block(m,e);
        double volume=0,energy=0,ratio=0;
        Tensor stress{},strain{};
        Id sample=row*m.rule.size();
        for (const auto& node:m.rule) {
            const auto q=evaluateSpace(e,node.bary);
            const double w=q.measure*node.weight;
            Tensor g{};
            for (int a=0;a<e.count;++a) for (int i=0;i<d;++i) for (int j=0;j<d;++j)
                g[3*i+j]+=u[e.nodes[a]][i]*q.gradients[a][j];
            double pressure=0;
            for (int a=0;a<block.np;++a) pressure+=node.bary[a]*state[nu+e.nodes[a]];
            const double free=uniform+(m.extension.empty()?0:m.extension[sample++]);
            const auto p=law.evaluate(g,pressure,factor*free);
            for (int a=0;a<e.count;++a) {
                auto& r=force[e.nodes[a]];
                for (int i=0;i<d;++i) for (int j=0;j<d;++j)
                    r[i]+=w*q.gradients[a][j]*p.piola[3*i+j];
            }
            for (int a=0;a<block.np;++a) {
                form.residual[nu+e.nodes[a]]+=w*node.bary[a]*p.volumeResidual;
                if (build) form.mass[e.nodes[a]]+=w*node.bary[a]*node.bary[a]/(2*law.shear());
            }
            if (expansion) {
                const auto cell=v.domain.elements[row].parent;
                for (int j=0;j<block.nu;++j) {
                    const auto& grad=q.gradients[block.node[j]];
                    double x=0;
                    for (int a=0;a<d;++a) for (int k=0;k<d;++k)
                        x+=block.direction[j][a]*p.dPdfree[3*a+k]*grad[k];
                    if (x!=0) expansion(block.index[j],cell,node.bary,q.point,w*x);
                }
                for (int j=0;j<block.np;++j) if (p.dRdfree!=0)
                    expansion(block.index[block.nu+j],cell,node.bary,q.point,w*node.bary[j]*p.dRdfree);
            }
            if (build) block.accumulate(q,node.bary,p,w,d);
            if (out) {
                volume+=w;
                energy+=w*p.energy;
                ratio+=w*p.J;
                for (int j=0;j<9;++j) {
                    stress[j]+=w*p.stress[j];
                    strain[j]+=w*p.strain[j];
                }
            }
        }
        if (build) block.scatter(matrix);
        if (out) {
            for (double& a:stress) a/=volume;
            for (double& a:strain) a/=volume;
            out->stress.push_back(stress);
            out->strain.push_back(strain);
            out->cellMeasure.push_back(volume);
            out->energyDensity.push_back(energy/volume);
            out->volumeRatio.push_back(ratio/volume);
            out->energy+=energy;
        }
    }
    for (Id i=0;i<n;++i) {
        const auto& f=supp.frames[i];
        for (int j=0;j<f.nfree;++j) form.residual[f.start+j]=dot(force[i],f.free[j]);
        if (out) {
            Point reaction{};
            for (int j=0;j<f.nfixed;++j) add(reaction,dot(force[i],f.fixed[j]),f.fixed[j]);
            Point position=v.points[i];
            if (m.finite()) add(position,1,u[i]);
            out->reactions.push_back(reaction);
            add(out->reaction,1,reaction);
            add(out->applied,factor,supp.loads[i]);
            add(out->moment,1,cross(position,reaction));
        }
    }
    if (build) {
        form.tangent.resize(m.dofs,m.dofs);
        form.tangent.setFromTriplets(matrix.begin(),matrix.end());
    }
    if (out) {
        out->displacement=std::move(u);
        if (m.study.mixed) out->pressure.assign(state.data()+nu,state.data()+m.dofs);
    }
    need(form.residual.allFinite(),"Nonfinite solid residual.");
    return form;
}

// Scale the two residual blocks to the same units (square root of work).
// Freeze this metric through a load increment so line-search comparisons
// cannot be affected by a changing material stiffness.
Vector meritWeights(const Form& form,Id nu) {
    Vector w(form.residual.size());
    for (Id i=0;i<Id(w.size());++i) {
        double d=std::abs(form.tangent.coeff(i,i));
        if (i>=nu) d+=form.mass[i-nu];
        if (d==0) d=form.tangent.col(i).norm();
        need(std::isfinite(d) && d>0,"Solid tangent has a free zero mode.");
        w[i]=1/std::sqrt(d);
    }
    return w;
}
void increment(const ModelData& m,double load,Vector& state,SolidSolution& out) {
    auto form=assemble(m,state,load,true);
    const auto& study=m.study;
    const auto gauges=study.mixed?pressureGauges(m.support,form.tangent):std::vector<Id>{};
    if (!gauges.empty()) {
        Id zeroCompliance=0;
        for (Id i=m.support.dofs;i<m.dofs;++i) if (form.tangent.coeff(i,i)==0) ++zeroCompliance;
        need(zeroCompliance<=m.support.dofs+gauges.size(),
             "Constrained mesh has too few free displacements to determine incompressible pressure. Refine the mesh.");
    }
    out.pressureGauges=gauges.size();
    const auto w=meritWeights(form,m.support.dofs);
    auto merit=[&](const Form& f) {return w.cwiseProduct(f.residual).norm();};
    double value=merit(form);
    // F=I+grad u and plane-stress thickness solves have a roundoff floor.
    const double floor=m.finite()?64*std::numeric_limits<double>::epsilon()*std::sqrt(m.elasticScale):0;
    const double scale=std::max(value,floor/study.tolerance);
    need(std::isfinite(scale),"Invalid initial solid residual.");
    for (Id it=0;;++it) {
        poll(m.check);
        out.residual=scale>0?value/scale:0;
        out.history.push_back(out.residual);
        out.loadHistory.push_back(load);
        if (out.residual<=study.tolerance) return;
        need(it<study.maxNewton,"Solid Newton iteration limit reached. Increase load steps or check constraints.");
        if (it) form=assemble(m,state,load,true);
        Vector rhs=-form.residual;
        applyGauges(form.tangent,rhs,form.mass,gauges);
        const auto dx=solveBlock(form.tangent,rhs,form.mass,study,out.linearIterations,m.check);
        bool accepted=false;
        for (double step=1;step>=1./1048576;step*=.5) {
            poll(m.check);
            Vector trial=state+step*dx;
            centrePressure(trial,m.support,gauges,m.space);
            double next;
            try {
                next=merit(assemble(m,trial,load,false));
            } catch (const std::domain_error&) {
                // Reject invalid trial deformation gradients or energy domains.
                continue;
            }
            // The merit includes every pressure equation, even those used
            // as temporary pins. An incompatible volume cannot pass silently.
            if (next<=value*(1-.0001*step) || next<=study.tolerance*scale) {
                value=next;
                state.swap(trial);
                accepted=true;
                ++out.iterations;
                break;
            }
        }
        need(accepted,"Solid Newton line search failed. Check volume compatibility, supports and load increments.");
    }
}
} // namespace

ElasticOperator elasticOperator(const Component& c,const SolidStudy& s,const Space& v,const Check& check) {
    need(!s.mixed,"The dynamic displacement operator requires a compressible law.");
    ElasticOperator op;
    auto model=std::make_shared<ModelData>(c,s,v,check,&op.support);
    op.support.loads=model->support.loads;
    op.region=model->region;
    op.nonlinear=model->finite();
    op.evaluate=[model](const Vector& u,Matrix* tangent,SolidSolution* out) -> Vector {
        auto f=assemble(*model,u,1,tangent!=nullptr,out);
        if (tangent) *tangent=std::move(f.tangent);
        return std::move(f.residual);
    };
    return op;
}
} // namespace solid_detail

SolidSolution solveSolid(const Component& c,const SolidStudy& study,const Check& check) {
    using namespace solid_detail;
    poll(check);
    validateSolid(c,study);
    SolidSolution out;
    out.space=buildSpace(c,domainSupport(c,Entity::Region,"",check),study.order,check);
    const ModelData model(c,study,out.space,check);
    Vector state=Vector::Zero(model.dofs);
    for (Id i=1;i<=study.loadSteps;++i) increment(model,double(i)/study.loadSteps,state,out);
    assemble(model,state,1,false,&out);
    poll(check);
    return out;
}

SolidLinearization linearizeSolid(const Component& c,const SolidStudy& study,
    std::span<const Point> displacement,std::span<const double> pressure,
    const EmitSolidEntry& tangent,const EmitExpansionEntry& expansion,const Check& check) {
    using namespace solid_detail;
    poll(check);
    validateSolid(c,study);
    SolidLinearization out;
    out.space=buildSpace(c,domainSupport(c,Entity::Region,"",check),study.order,check);
    const ModelData model(c,study,out.space,check);
    const Id n=out.space.points.size(),nu=model.support.dofs;
    need(displacement.empty() || displacement.size()==n,"Wrong displacement count for solid tangent.");
    need(pressure.empty() || pressure.size()==model.dofs-nu,"Wrong pressure count for solid tangent.");
    out.displacement.resize(n);
    out.directions.reserve(nu);
    out.state.resize(model.dofs);
    for (Id i=0;i<n;++i) {
        const auto& f=model.support.frames[i];
        const auto value=displacement.empty()?Point{}:displacement[i];
        vectorInput(value,c.mesh.dimension);
        auto& u=out.displacement[i];
        u=f.prescribed;
        for (int j=0;j<f.nfree;++j) {
            out.directions.push_back({i,f.free[j]});
            out.state[f.start+j]=dot(value,f.free[j]);
            add(u,out.state[f.start+j],f.free[j]);
        }
    }
    for (Id i=0;i<pressure.size();++i) {
        need(std::isfinite(pressure[i]),"Nonfinite comparison pressure.");
        out.state[nu+i]=pressure[i];
    }
    const auto form=assemble(model,Eigen::Map<const Vector>(out.state.data(),model.dofs),1,true,nullptr,expansion);
    if (study.mixed) out.gauges=pressureGauges(model.support,form.tangent);
    out.residual.resize(model.dofs);
    for (Id i=0;i<model.dofs;++i) {
        poll(check,i);
        out.residual[i]=form.residual[i];
        if (tangent) for (Matrix::InnerIterator entry(form.tangent,i);entry;++entry)
            if (entry.value()!=0) tangent(entry.row(),entry.col(),entry.value());
    }
    poll(check);
    return out;
}
} // namespace penta::mp
