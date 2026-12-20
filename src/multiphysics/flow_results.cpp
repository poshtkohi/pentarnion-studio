#include "flow_internal.hpp"

namespace penta::mp::flow_detail {
Viscosity viscosity(const FlowRegion& r,double g2,const Point& x,double time) {
    const double base=r.viscosityLaw?r.viscosityLaw(x,time):r.viscosity;
    need(base>0 && std::isfinite(base) && g2>=0 && std::isfinite(g2),
         "Fluid viscosity must be positive and shear rate finite.");
    Viscosity m{base,0};
    const double exponent=(r.index-1)*.5;
    if(r.rheology=="carreau") {
        const double lambda2=r.timeConstant*r.timeConstant;
        const double y=1+lambda2*g2;
        const double part=(base-r.infiniteViscosity)*std::pow(y,exponent);
        m={r.infiniteViscosity+part,part*exponent*lambda2/y};
    } else if(r.rheology!="newtonian") {
        const double y=g2+r.regularization*r.regularization;
        if(r.rheology=="power_law") {
            const double scaled=base*std::pow(y,exponent);
            m={scaled,scaled*exponent/y};
        } else {
            const double part=r.yieldStress/std::sqrt(y);
            m={base+part,-.5*part/y};
        }
    }
    need(m.mu>0 && std::isfinite(m.mu) && std::isfinite(m.derivative),
         "Invalid viscosity or tangent. Check fluid parameters and regularization.");
    return m;
}

namespace {
void datum(const System& s,std::vector<double>& pressure) {
    if(s.gauges.empty()) return;
    std::vector<bool> pinned(s.groups);
    for(Id i=0;i<pressure.size();++i) {
        const auto& pins=s.gauges;
        if(std::binary_search(pins.begin(),pins.end(),s.pressureColumns[i]))
            pinned[s.components[i]]=true;
    }
    std::vector<long double> sum(s.groups),volume(s.groups);
    for(const auto& e:s.volume.elements) {
        const Id g=s.components[e.nodes[0]];
        if(!pinned[g]) continue;
        for(const auto& qp:quadrature(s.dim,s.degree)) {
            const double w=mapGeometry(e.geometry,qp.bary).measure*qp.weight;
            volume[g]+=w;
            for(int i=0;i<=s.dim;++i) sum[g]+=w*qp.bary[i]*pressure[e.nodes[i]];
        }
    }
    for(Id i=0;i<pressure.size();++i) {
        const auto g=s.components[i];
        if(pinned[g]) pressure[i]-=double(sum[g]/volume[g]);
    }
}
Tensor stress(const Sample& v,double mu) {
    auto sigma=v.twiceStrain;
    for(auto& x:sigma) x*=mu;
    for(int k=0;k<3;++k) sigma[4*k]-=v.pressure;
    return sigma;
}
} // namespace

void results(System&& s,const FlowStudy& study,const FlowStep& step,FlowSolution& out,const Check& check) {
    const auto time=step.time;
    out.pressureGauges=s.gauges.size();
    datum(s,out.pressure);
    const auto n=s.volume.elements.size(),m=s.faces.size();
    out.stress.resize(n);
    out.viscosity.resize(n);
    out.divergence.resize(n);
    out.vorticity.resize(n);
    for(Id i=0;i<n;++i) {
        poll(check,i);
        const auto& e=s.volume.elements[i];
        const auto& r=study.regions[s.material[i]];
        for(const auto& qp:quadrature(s.dim,s.degree)) {
            const auto q=evaluateSpace(e,qp.bary);
            const auto w=qp.weight*q.measure;
            const auto a=w/e.measure;
            const Sample v(e,qp.bary,q,out.velocity,out.pressure);
            const auto mu=viscosity(r,v.shear2,q.point,time).mu;
            const auto sigma=stress(v,mu);
            for(int j=0;j<9;++j) out.stress[i][j]+=a*sigma[j];
            out.viscosity[i]+=a*mu;
            out.divergence[i]+=a*v.divergence;
            out.divergenceL2+=w*v.divergence*v.divergence;
            out.divergenceMax=std::max(out.divergenceMax,std::abs(v.divergence));
            const auto& g=v.gradient;
            add(out.vorticity[i],a,{g[7]-g[5],g[2]-g[6],g[3]-g[1]});
        }
    }
    out.divergenceL2=std::sqrt(out.divergenceL2);
    std::vector<Id> local;
    if(step.wallLoad) {
        local.resize(s.surface.points.size());
        for(Id i=0;i<s.surface.domain.vertices.size();++i)
            local[i]=s.volume.domain.local.at(s.surface.domain.vertices[i]);
        for(const auto& [edge,i]:s.surface.edges) local[i]=s.volume.edges.at(edge);
    }
    out.flowRate.resize(m);
    out.force.resize(m);
    out.wallShear.resize(m);
    for(Id i=0;i<m;++i) {
        poll(check,i);
        const auto& f=s.faces[i];
        const auto& e=s.surface.elements[i];
        const auto& vol=s.volume.elements[f.owner];
        const auto& r=study.regions[s.material[f.owner]];
        const auto id=s.surface.domain.elements[i].parent;
        for(const auto& qp:quadrature(s.dim-1,s.degree)) {
            const auto q=f.evaluate(e,vol,qp.bary);
            const auto w=qp.weight*q.measure;
            const auto b=f.volumeBary(qp.bary,s.dim);
            const Sample v(vol,b,evaluateSpace(vol,b),out.velocity,out.pressure);
            const auto mu=viscosity(r,v.shear2,q.point,time).mu;
            const auto sigma=stress(v,mu);
            out.flowRate[id]+=w*dot(q.normal,v.velocity);
            // Stress * n is the traction applied to the fluid. Reverse its
            // sign for the load on a neighbouring solid, then remove the
            // normal component before integrating the local wall shear.
            Point force{};
            for(int j=0;j<s.dim;++j) for(int k=0;k<s.dim;++k)
                force[j]-=sigma[3*j+k]*q.normal[k];
            add(out.force[id],w,force);
            if(step.wallLoad) for(int j=0;j<e.count;++j) {
                Point contribution{};
                add(contribution,w*q.values[j],force);
                step.wallLoad(id,local[e.nodes[j]],contribution);
            }
            add(force,-dot(force,q.normal),q.normal);
            add(out.wallShear[id],w/e.measure,force);
        }
    }
    need(std::isfinite(out.divergenceL2),"Nonfinite flow divergence.");
    for(Id i=0;i<m;++i) {
        need(std::isfinite(out.flowRate[i]),"Nonfinite boundary flow.");
        validate(out.force[i],s.dim);
        validate(out.wallShear[i],s.dim);
    }
    out.space=std::move(s.volume);
}
} // namespace penta::mp::flow_detail
