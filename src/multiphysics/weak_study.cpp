#include "penta/weak_study.hpp"
#include "penta/verification.hpp"
#include "penta/interfaces.hpp"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Vec=std::vector<double>;
using Indices=std::vector<Id>;
using Read=std::span<const double>;
using Write=std::span<double>;
using Entries=std::vector<JacobianEntry>;
void require(bool ok,const char* text) {if(!ok) throw std::invalid_argument(text);}

struct Link {
    Indices from,to;
    CouplingMap projection;
    bool exchange;
    double rate;
};
struct Compiled {
    std::vector<WeakSystem> systems;
    std::vector<Link> links;
    Indices starts,offsets{0};
    Vec initial,weights;
    std::vector<bool> fixed;
    Check check;
    Limits limits;
    explicit Compiled(const WeakStudy& model,Check callback):check(std::move(callback)),limits(model.solver.limits) {
        require(!model.blocks.empty() && model.blocks.size()<=64 && model.links.size()<=128,
                "Invalid number of components or links.");
        std::map<std::string,std::pair<Id,Id>> names;
        Id fieldIndex=0;
        for(const auto& block:model.blocks) {
            if(check) check();
            const Id base=initial.size();
            starts.push_back(base);
            auto plan=block.plan;
            plan.limits.maxDofs=std::min(plan.limits.maxDofs,limits.maxDofs-base);
            plan.limits.maxCells=std::min(plan.limits.maxCells,limits.maxCells);
            plan.limits.maxBytes=std::min(plan.limits.maxBytes,limits.maxBytes);
            if(!model.times.empty()) plan.startTime=model.times.front();
            auto& sys=systems.emplace_back(block.component,plan,check);
            require(sys.initial.size()<=limits.maxDofs-base,"System exceeds the coupled DOF budget.");
            initial.insert(initial.end(),sys.initial.begin(),sys.initial.end());
            weights.insert(weights.end(),sys.weights.begin(),sys.weights.end());
            fixed.resize(initial.size());
            for(auto row:sys.fixedRows) fixed[base+row]=true;
            for(Id j=0;j<plan.fields.size();++j) {
                const auto& name=plan.fields[j].name;
                require(names.emplace(name,std::pair{systems.size()-1,j}).second,
                        "Weak field names must be unique across components.");
                if(!model.restart.empty()) {
                    auto it=model.restart.find(name);
                    require(it!=model.restart.end() && it->second.size()==sys.offsets[j+1]-sys.offsets[j],
                            "Incomplete or incompatible weak restart.");
                    for(Id i=0;i<it->second.size();++i) {
                        const auto row=base+sys.offsets[j]+i;
                        const double v=it->second[i];
                        require(std::isfinite(v),"Nonfinite weak restart.");
                        if(fixed[row]) {
                            require(std::abs(initial[row]-v)<=model.solver.absoluteTolerance+
                                model.solver.tolerance*std::max(1.,std::abs(initial[row])),
                                "Restart conflicts with prescribed values at the initial time.");
                        } else initial[row]=v;
                    }
                }
                offsets.push_back(base+sys.offsets[j+1]);
                ++fieldIndex;
            }
        }
        require(model.restart.empty() || (model.restart.size()==fieldIndex && !model.times.empty()),
                "Restart requires a matching transient field set.");
        struct Support { Domain domain; Indices rows; std::string unit; };
        auto support=[&](const std::string& name,const std::string& patch){
            require(names.contains(name),"Link references an unknown field.");
            const auto [k,j]=names.at(name);
            const auto& block=model.blocks[k];
            const auto& system=systems[k];
            const auto& field=block.plan.fields[j];
            require(!field.global && (patch.empty() || field.location==Entity::Region),
                    "Link requires spatial fields. Boundary traces require region fields.");
            require(block.component.mesh.midpoints.empty(),"Use straight elements for nonmatching projection.");
            const auto& full=system.spaces[j].domain;
            Support s{patch.empty()?full:domainSupport(block.component,Entity::Boundary,patch,check),{},field.unit};
            if(!patch.empty()) for(const auto& facet:s.domain.elements) {
                require(std::any_of(facet.owners.begin(),facet.owners.end(),[&](Id owner){
                    return owner<full.elementOf.size() && full.elementOf[owner]!=noDomainIndex;
                }),"Boundary trace is outside the selected field region.");
            }
            for(auto id:s.domain.vertices) {
                const auto local=full.local.at(id);
                require(local<full.points.size(),"Link trace outside field.");
                s.rows.push_back(starts[k]+system.offsets[j]+local);
            }
            return s;
        };
        double storage=0;
        for(const auto& l:model.links) {
            require(l.source!=l.target && l.rate>0 && std::isfinite(l.rate) &&
                    (l.mode=="exchange" || l.mode=="one_way" || l.mode=="mean"),"Invalid coupling link.");
            auto from=support(l.source,l.sourceBoundary),to=support(l.target,l.targetBoundary);
            scaleToSI(from.unit,to.unit);
            CouplingMap projection;
            if(l.mode=="mean") {
                const double area=from.domain.measure;
                require(area>0 && double(to.rows.size())*from.rows.size()<=limits.maxBytes/128.,
                        "Mean coupling is too large. Use a global weak equation.");
                projection.sourceWeights=from.domain.weights;
                projection.targetWeights=to.domain.weights;
                projection.offsets.push_back(0);
                for(Id i=0;i<to.rows.size();++i) {
                    if(check && !(i%64)) check();
                    for(Id j=0;j<from.rows.size();++j) {
                        projection.columns.push_back(j);
                        projection.weights.push_back(from.domain.weights[j]/area);
                    }
                    projection.offsets.push_back(projection.columns.size());
                }
            } else projection=couplingMap(from.domain,to.domain,check);
            storage+=projection.weights.size()*24.+(from.rows.size()+to.rows.size())*24.;
            require(storage<limits.maxBytes/2.,"Overlapping coupling maps exceed memory budget.");
            links.push_back({std::move(from.rows),std::move(to.rows),std::move(projection),l.mode=="exchange",l.rate});
        }
    }
    // W = target nodal measures. With B = [-P,I], exchange adds
    // B^T W k B to the tangent. A prescribed test row stays constrained.
    void connect(Read x,Write y,Entries* J,WeakSnapshot* frame) const {
        for(const auto& l:links) {
            const auto& p=l.projection;
            double amount=0,reverse=0;
            for(Id i=0;i<l.to.size();++i) {
                if(check && !(i%64)) check();
                const auto row=l.to[i];
                const double scale=l.rate*p.targetWeights[i];
                const Id begin=p.offsets[i],end=p.offsets[i+1];
                double v=x[row];
                for(Id a=begin;a<end;++a) v-=p.weights[a]*x[l.from[p.columns[a]]];
                const auto load=scale*v;
                amount-=load;
                auto add=[&](Id r,double c) {
                    if(fixed[r]) return;
                    y[r]+=c*load;
                    if(!J) return;
                    if(J->size()+end-begin+1>limits.maxBytes/(2*sizeof(JacobianEntry)))
                        throw std::length_error("Coupled tangent too large. Use matrix-free Newton-Krylov.");
                    J->push_back({r,row,c*scale});
                    for(Id b=begin;b<end;++b) J->push_back({r,l.from[p.columns[b]],-c*scale*p.weights[b]});
                };
                add(row,1);
                if(l.exchange) for(Id a=begin;a<end;++a) {
                    add(l.from[p.columns[a]],-p.weights[a]);
                    reverse+=p.weights[a]*load;
                }
            }
            if(frame) {
                frame->linkRates.push_back(amount);
                frame->linkDefects.push_back(amount+reverse);
            }
        }
    }

    WeakSnapshot advance(const WeakStudy& model,Read guess,double time,double dt) const {
        NonlinearPlan plan=model.solver;
        plan.offsets=offsets;
        Vec velocity(dt?guess.size():0);
        const double alpha=dt?1./dt:0;
        auto action=[&](Read x,Read dir,Write out,Entries* entries) {
            if(entries) entries->clear();
            if(dt) for(Id i=0;i<x.size();++i) velocity[i]=(x[i]-guess[i])*alpha;
            Entries additions;
            for(Id k=0;k<systems.size();++k) {
                const Id start=starts[k],n=systems[k].initial.size();
                const auto v=dt?Read(velocity).subspan(start,n):Read{};
                auto y=out.subspan(start,n);
                if(!dir.empty()) systems[k].product(time,x.subspan(start,n),v,alpha,dir.subspan(start,n),y,check);
                else {
                    systems[k].assemble(time,x.subspan(start,n),v,alpha,y,entries?&additions:nullptr,check);
                    if(entries) {
                        if(entries->size()+additions.size()>limits.maxBytes/(2*sizeof(JacobianEntry)))
                            throw std::length_error("Combined tangent exceeds memory budget.");
                        for(const auto& a:additions) entries->push_back({start+a.row,start+a.column,a.value});
                    }
                }
            }
            connect(dir.empty()?x:dir,out,entries,nullptr);
        };
        ResidualFunction fn=[&](Read x,Write y,Entries* j){action(x,{},y,j);};
        plan.product=[&](Read x,Read d,Write y){action(x,d,y,nullptr);};
        WeakSnapshot frame;
        frame.time=time;
        frame.solve=solveNonlinear(fn,Vec(guess.begin(),guess.end()),plan,check);
        const auto& x=frame.solve.values;
        frame.residual.resize(x.size());
        fn(x,frame.residual,nullptr);
        if(!links.empty()) {
            Vec unused(x.size());
            connect(x,unused,nullptr,&frame);
        }
        if(model.checkTangent) frame.tangentError=checkTangent(fn,[&](Read d,Write y){plan.product(x,d,y);},x,check);
        return frame;
    }
    void saveSpaces(WeakSeries& result) {
        result.weights=std::move(weights);
        result.offsets=std::move(offsets);
        for(auto& sys:systems) for(auto& space:sys.spaces) result.spaces.push_back(std::move(space));
    }
};
double parameter(WeakStudy& p,const std::string& name,std::optional<double> value) {
    Parameter* found=nullptr;
    for(auto& b:p.blocks) for(auto& a:b.plan.parameters) if(a.name==name) {
        require(!found,"Qualify the study parameter with a unique name.");
        found=&a;
    }
    require(found,"Study parameter is not declared.");
    const auto old=found->value;
    if(value) found->value=*value;
    return old;
}
WeakSeries run(const WeakStudy& m,const Check& check) {
    auto& times=m.times;
    require(m.maxSteps && m.maxSteps<=100000 && times.size()<=1001 && m.parameters.size()<=1000 &&
            m.continuation.empty()==m.parameters.empty() &&
            (times.empty() || (times.size()>1 && m.parameters.empty())),"Invalid times or continuation grid.");
    require((!m.adaptive || !times.empty()) && m.rtol>0 && m.atol>0 && std::isfinite(m.atol+m.rtol),
            "Adaptive stepping needs time points and positive tolerances.");
    for(Id i=0;i<times.size();++i) require(std::isfinite(times[i]) && (i==0 || times[i]>times[i-1]),
                                         "Provide increasing finite times.");
    WeakSeries result;
    const auto nFrames=std::max<Id>({1,times.size(),m.parameters.size()});
    auto budget=[&](const Compiled& graph) {
        require(nFrames*(24.*graph.initial.size()+8.*(m.solver.maxIterations+2*double(m.links.size())+1))
                <=m.solver.limits.maxBytes/2.,"Too many snapshots. Reduce the saved grid or mesh.");
    };
    if(!m.parameters.empty()) {
        WeakStudy current=m;
        for(auto value:m.parameters) {
            require(std::isfinite(value),"Invalid continuation parameter.");
            parameter(current,m.continuation,value);
            Compiled graph(current,check);
            budget(graph);
            auto frame=graph.advance(current,result.frames.empty()?graph.initial:result.frames.back().solve.values,0,0);
            frame.parameter=value;
            result.frames.push_back(std::move(frame));
            if(result.frames.size()==nFrames) graph.saveSpaces(result);
        }
        result.steps=nFrames;
        return result;
    }
    Compiled graph(m,check);
    budget(graph);
    if(times.empty()) result.frames.push_back(graph.advance(m,graph.initial,0,0));
    else {
        WeakSnapshot state;
        state.time=times[0];
        state.solve.values=graph.initial;
        state.residual.resize(graph.initial.size());
        Vec unused(graph.initial.size());
        graph.connect(state.solve.values,unused,nullptr,&state);
        result.frames.push_back(state);
        double h=times[1]-times[0];
        for(Id i=1;i<times.size();++i) {
            const auto end=times[i];
            while(state.time<end) {
                if(check) check();
                require(result.steps+result.rejected<m.maxSteps,"Exceeded integration step budget.");
                const auto stop=m.adaptive?std::min(end,state.time+h):end;
                const double dt=stop-state.time;
                require(dt>0 && std::isfinite(dt),"Step underflow or overflow.");
                auto trial=graph.advance(m,state.solve.values,stop,dt);
                if(m.adaptive) {
                    const auto mid=std::midpoint(state.time,stop);
                    require(mid>state.time && mid<stop,"Adaptive step underflow.");
                    auto half=graph.advance(m,state.solve.values,mid,mid-state.time);
                    auto refined=graph.advance(m,half.solve.values,stop,stop-mid);
                    double err=0;
                    for(Id j=0;j<graph.initial.size();++j) {
                        const auto u=refined.solve.values[j];
                        const auto scale=m.atol+m.rtol*std::max(std::abs(state.solve.values[j]),std::abs(u));
                        err=std::max(err,std::abs(u-trial.solve.values[j])/scale);
                    }
                    h=dt*std::clamp(.9/std::sqrt(std::max(err,1.e-14)),.2,2.);
                    if(err>1) {++result.rejected; continue;}
                    trial=std::move(refined);
                }
                ++result.steps;
                state=std::move(trial);
            }
            result.frames.push_back(state);
        }
    }
    graph.saveSpaces(result);
    return result;
}
} // namespace

WeakSeries solveWeakStudy(const WeakStudy& model,const Check& check) {
    auto result=run(model,check);
    if(!model.sensitivity.empty()) {
        require(model.sensitivity!=model.continuation && model.increment>0 && std::isfinite(model.increment),
                "Set a distinct sensitivity parameter and a positive increment.");
        auto perturbed=model;
        const auto z=parameter(perturbed,model.sensitivity,{});
        const auto h=model.increment;
        require(z+h>z && z-h<z && std::isfinite(z+h) && std::isfinite(z-h) &&
                std::isfinite(2*h),"Unresolvable sensitivity increment.");
        parameter(perturbed,model.sensitivity,z+h);
        result.sensitivity=run(perturbed,check).frames.back().solve.values;
        parameter(perturbed,model.sensitivity,z-h);
        auto minus=run(perturbed,check);
        for(Id j=0;j<result.sensitivity.size();++j) {
            result.sensitivity[j]=(result.sensitivity[j]-minus.frames.back().solve.values[j])/(2*h);
            require(std::isfinite(result.sensitivity[j]),"Sensitivity overflow.");
        }
    }
    return result;
}
} // namespace penta::mp
