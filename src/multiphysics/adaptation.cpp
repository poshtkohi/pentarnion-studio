#include "penta/adaptation.hpp"
#include "penta/goal.hpp"
#include "mesh_controls.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Values=std::vector<std::vector<double>>;
void require(bool ok,const char* why) { if (!ok) throw std::invalid_argument(why); }
void poll(const Check& check,Id i=0) {if (check && i%128==0) check();}
template<class T> const T& named(const std::vector<T>& items,const std::string& name) {
    auto it=std::find_if(items.begin(),items.end(),[&](const auto& item){return item.name==name;});
    if (it==items.end()) throw std::invalid_argument("Unknown adaptive study name '"+name+"'.");
    return *it;
}
struct Block {
    Id offset,width;
    bool mark;
    Space space;
};
struct Layout {
    Id dofs=0,monitor=0;
    std::vector<Block> blocks;
    Layout(const Component& c,const SystemStudy& study,Discretization& config,
           const SpatialOptions& a,const Check& check) {
        const auto n=study.fields.size();
        if (config.orders.empty()) config.orders.assign(n,1);
        if (config.localOrders.empty()) config.localOrders.resize(n);
        require(config.orders.size()==n && config.localOrders.size()==n,"Specify one order per study field.");
        Id offset=0;
        for (Id j=0;j<n;++j) {
            const auto& f=named(c.fields,study.fields[j]);
            require(f.width && f.width<=16-offset,"At most sixteen real field coordinates.");
            if (f.name==a.field) monitor=j;
            const bool mark=a.indicatorFields.empty() ||
                std::find(a.indicatorFields.begin(),a.indicatorFields.end(),f.name)!=a.indicatorFields.end();
            auto d=domainSupport(c,f.location,f.selection,check);
            auto& local=config.localOrders[j];
            require(config.orders[j]==1 || config.orders[j]==2,"Unknown polynomial order.");
            if (local.empty()) local.assign(d.elements.size(),config.orders[j]);
            require(local.size()==d.elements.size(),"Wrong number of local orders.");
            auto space=buildSpace(c,d,local,check);
            config.orders[j]=*std::max_element(local.begin(),local.end());
            dofs+=space.points.size()*f.width;
            if (dofs>study.limits.maxDofs) throw std::length_error("Adaptive mesh exceeds DOF limit.");
            blocks.push_back({offset,f.width,mark,std::move(space)});
            offset+=f.width;
        }
        require(a.coordinate<blocks.at(monitor).width,"Coordinate outside the monitored field.");
    }
};
Values state(const StudyResult& r) {
    Values x;
    for (const auto& u:r.solution.final.fields) x.push_back(u.values);
    return x;
}
Values transfer(const Refinement& map,const Layout& old,const Layout& next,const Values& x,const Check& check) {
    Values y;
    if (x.empty()) return y;
    for (Id j=0;j<old.blocks.size();++j) {
        const auto& b=old.blocks[j];
        for (Id k=0;k<b.width;++k)
            y.push_back(transferSpace(map,b.space,next.blocks.at(j).space,x.at(b.offset+k),check));
    }
    require(y.size()==x.size(),"Transfer coordinate mismatch.");
    return y;
}

// Each refinement inherits the exact support of every field. A selected P1
// cell is promoted together with its vertex patch so the new edge functions
// include unconstrained ones. Mixed faces retain the lower degree trace.
struct Update {
    Refinement map;
    Component component;
    Discretization config;
    Update(const AdaptiveStudy& old,const Layout& layout,const SystemStudy& st,
           const std::vector<Id>& split,const std::vector<bool>& raise,const Check& check) {
        const auto& c=old.component;
        if (!split.empty()) {
            map=refineMesh(c.mesh,split,st.limits,check);
            if (!c.mesh.midpoints.empty()) curveChildren(c.mesh,map,check);
            component=mesh_detail::nextComponent(c,map,check);
        } else component=c;
        config=old.space;
        for (Id j=0;j<layout.blocks.size();++j) {
            const auto& d=layout.blocks[j].space.domain;
            auto& orders=config.localOrders[j];
            for (Id i=0;i<d.elements.size();++i) for (Id owner:d.elements[i].owners)
                if (owner!=noDomainIndex && raise.at(owner)) orders[i]=2;
            if (split.empty()) continue;
            const auto& parents=d.location==Entity::Region?map.cellParents:
                                d.location==Entity::Boundary?map.boundaryParents:map.interfaceParents;
            std::vector<int> result;
            for (auto p:parents) {
                const auto row=d.elementOf.at(p);
                if (row!=noDomainIndex) result.push_back(orders.at(row));
            }
            orders=std::move(result);
        }
    }
    // Preserve nodal initial data for fresh solves and subsequent restarts.
    // A vector-valued field carries uniform coordinates, not a nodal array.
    void transferInitial(const Layout& old,const Layout& fine,const SystemStudy& st,const Check& check) {
        for (auto& f:component.fields) if (f.width==1 && f.initial.size()>1) {
            auto pos=std::find(st.fields.begin(),st.fields.end(),f.name);
            if (pos==st.fields.end()) continue;
            const Id j=pos-st.fields.begin();
            f.initial=transferSpace(map,old.blocks[j].space,fine.blocks[j].space,f.initial,check);
        }
    }
};

double metric(const AdaptiveStudy& r,const SystemStudy& st,const Layout& l,
              const SpatialOptions& a,const Check& check) {
    const auto& b=l.blocks.at(l.monitor);
    const auto& fe=b.space;
    const auto& u=r.solved.solution.final.fields.at(b.offset+a.coordinate);
    if (a.quantity=="maximum") return *std::max_element(u.values.begin(),u.values.end());
    if (a.quantity=="minimum") return *std::min_element(u.values.begin(),u.values.end());
    if (a.quantity=="mean") return average(fe,u.values,check);
    if (a.quantity=="integral") return integrate(fe,u.values,check);
    if (a.quantity=="source") return u.integratedSource;
    if (a.quantity=="joule_power") {
        require(named(r.component.fields,st.fields[l.monitor]).physics=="heat","Monitor power on a heat field.");
        return u.jouleBulk+u.jouleContact;
    }
    const auto& sel=named(r.component.selections,a.boundary);
    auto side=domainSupport(r.component,sel.entity,sel.name,check);
    return spaceFlux(fe.domain,side,u.faceFlux,check);
}

// Integrate the three squared norms in the fine space. Squaring individual
// components avoids an assumption about the algebra's product or norm.
bool compareFields(SpatialLevel& row,const Layout& l,const StudyResult& r,const Values& old,
                   const SpatialOptions& a,const Check& check) {
    bool pass=true;
    for (const auto& b:l.blocks) {
        const auto& fe=b.space;
        long double diff=0,x=0,y=0;
        if (!old.empty()) for (Id i=0;i<fe.elements.size();++i) {
            poll(check,i);
            const auto& e=fe.elements[i];
            for (const auto& q:quadrature(e.geometry.dim,e.geometry.order==1?4:7)) {
                const auto v=evaluateSpace(e,q.bary);
                const auto weight=q.weight*v.measure;
                for (Id k=b.offset;k<b.offset+b.width;++k) {
                    const auto& data=r.solution.final.fields[k].values;
                    long double u=0,w=0;
                    for (int j=0;j<e.count;++j) {
                        u+=v.values[j]*data.at(e.nodes[j]);
                        w+=v.values[j]*old.at(k).at(e.nodes[j]);
                    }
                    x+=u*u*weight; y+=w*w*weight;
                    diff+=(u-w)*(u-w)*weight;
                }
            }
        }
        const double change=double(std::sqrt(diff/fe.measure));
        const double scale=double(std::sqrt(std::max(x,y)/fe.measure));
        require(std::isfinite(change+scale),"Invalid field norm.");
        row.rms.push_back(change);
        row.relativeRms.push_back(scale>0?change/scale:0.);
        row.fieldChange=std::max(row.fieldChange,row.relativeRms.back());
        pass=pass && change<=a.fieldAtol+a.fieldRtol*scale;
    }
    return pass;
}
struct Indicators {
    std::vector<double> rough;
    std::vector<bool> linear;
};
Indicators score(AdaptiveStudy& r,const Layout& l,SpatialOptions a,const Check& check) {
    if (a.indicator=="goal") a.indicator="combined";
    const Id n=r.component.mesh.cells.size();
    r.scores.assign(n,0);
    Indicators marks;
    marks.rough.assign(n,0);
    marks.linear.resize(n);
    for (const auto& block:l.blocks) {
        const auto& fe=block.space;
        const auto& d=fe.domain;
        for (Id k=0;k<block.width;++k) {
            const bool monitor=&block==&l.blocks.at(l.monitor) && k==a.coordinate;
            if (!monitor && !block.mark) continue;
            // Corner recovery and cell-average flux jump are low-order
            // diagnostics. Include the hierarchical quadratic surplus.
            auto u=r.solved.solution.final.fields.at(block.offset+k);
            u.points=d.points;
            u.values.resize(d.points.size());
            auto indicators=estimateSpatial(d,u,check);
            const auto& x=r.solved.solution.final.fields.at(block.offset+k).values;
            for (Id i=0;i<d.elements.size();++i) {
                poll(check,i);
                const auto& e=fe.elements[i];
                int edge=0;
                double surplus=0;
                for (int v=0;v<d.corners;++v) for (int w=v+1;w<d.corners;++w,++edge) {
                    const int slot=e.edgeSlots[edge];
                    if (slot<0) continue;
                    const auto h=x.at(e.nodes[slot])-std::midpoint(x.at(e.nodes[v]),x.at(e.nodes[w]));
                    const auto& g=d.elements[i].gradients[v];
                    surplus+=h*h*std::inner_product(g.begin(),g.end(),g.begin(),0.);
                }
                indicators.recovery[i]=std::hypot(indicators.recovery[i],std::sqrt(surplus*e.measure));
            }
            auto weights=mesh_detail::energy(indicators,a);
            if (block.mark) for (Id i=0;i<d.elements.size();++i) {
                const auto owners=d.elements[i].owners;
                const auto v=weights[i]/block.width/(owners[1]==noDomainIndex?1:2);
                const auto j=indicators.jump[i],s=indicators.residual[i];
                for (Id owner:owners) if (owner!=noDomainIndex) {
                    r.scores.at(owner)+=v;
                    if (fe.elements[i].order==1) marks.linear.at(owner)=true;
                    // Ratio of flux mismatch to the combined local load.
                    if (j+s>0) marks.rough.at(owner)=std::max(marks.rough[owner],j/(j+s));
                }
            }
            if (monitor) {
                r.jump=std::move(indicators.jump);
                r.residual=std::move(indicators.residual);
                r.recovery=std::move(indicators.recovery);
                for (auto& w:weights) w=std::sqrt(w);
                r.indicators=std::move(weights);
            }
        }
    }
    return marks;
}
struct Choice {
    std::vector<Id> split;
    std::vector<bool> raised;
    Id marked=0,promoted=0;
};
Choice choose(const AdaptiveStudy& r,const Indicators& index,const SpatialOptions& a,bool hp) {
    Choice out;
    const auto& mesh=r.component.mesh;
    auto selected=mesh_detail::mark(r.scores,a);
    if (selected.empty()) {
        selected.resize(mesh.cells.size());
        std::iota(selected.begin(),selected.end(),0);
    }
    out.marked=selected.size();
    out.raised.resize(mesh.cells.size());
    std::vector<bool> patch(mesh.vertices.size());
    for (Id i:selected) {
        if (!hp || !index.linear[i] || index.rough[i]>.75) out.split.push_back(i);
        else for (int j=0;j<=mesh.dimension;++j) patch.at(mesh.cells[i].nodes[j])=true;
    }
    // Include the immediate patch so a promotion cannot add only constrained
    // edge DOFs. Already quadratic elements remain quadratic on subdivision.
    for (Id i=0;i<mesh.cells.size();++i) if (index.linear[i])
        for (int j=0;j<=mesh.dimension;++j) if (patch.at(mesh.cells[i].nodes[j])) {
            out.raised[i]=true;
            ++out.promoted;
            break;
        }
    return out;
}
void goal(AdaptiveStudy& r,const Layout& layout,const SystemStudy& st,const SpatialOptions& a,
          HpLevel& hp,Id& work,const Check& check) {
    const auto& mesh=r.component.mesh;
    const bool allP1=std::all_of(r.space.orders.begin(),r.space.orders.end(),[](int p){return p==1;});
    // P1 solutions admit pure p enrichment. Once P2 is in use we lift
    // onto uniformly split quadratic cells for an independent test space.
    std::vector<Id> split(allP1?0:mesh.cells.size());
    std::iota(split.begin(),split.end(),0);
    Update fine(r,layout,st,split,std::vector<bool>(mesh.cells.size(),true),check);
    Layout enriched(fine.component,st,fine.config,a,check);
    if (enriched.dofs>a.maxWork-work) throw std::length_error("Goal work limit.");
    fine.transferInitial(layout,enriched,st,check);
    auto x=transfer(fine.map,layout,enriched,state(r.solved),check);
    auto estimate=dualEstimate({"Goal",{std::move(fine.component)}},st,fine.config,x,
        layout.blocks[layout.monitor].offset+a.coordinate,a.quantity=="mean",check);
    work+=estimate.dofs;
    hp.goal=estimate.correction;
    r.goalIndicators.assign(mesh.cells.size(),0.);
    for (Id i=0;i<estimate.indicators.size();++i)
        r.goalIndicators.at(allP1?i:fine.map.cellParents.at(i))+=estimate.indicators[i];
    r.scores=r.goalIndicators;
    const auto& domain=layout.blocks[layout.monitor].space.domain;
    for (Id i=0;i<domain.elements.size();++i) {
        const auto owners=domain.elements[i].owners;
        r.indicators[i]=r.scores.at(owners[0]);
        if (owners[1]!=noDomainIndex) r.indicators[i]=std::midpoint(r.indicators[i],r.scores.at(owners[1]));
    }
}
void addDiagnostics(AdaptiveReport& a,const AdaptiveReport& b) {
    auto join=[](auto& left,const auto& right){left.insert(left.end(),right.begin(),right.end());};
    join(a.times,b.times); join(a.steps,b.steps); join(a.errors,b.errors);
    join(a.orders,b.orders); join(a.iterations,b.iterations);
    join(a.eventTimes,b.eventTimes); join(a.eventIndices,b.eventIndices);
    a.rejected+=b.rejected; a.errorFailures+=b.errorFailures; a.convergenceFailures+=b.convergenceFailures;
}
void dynamicStudy(AdaptiveStudy& r,const SystemStudy& st,StudyPlan plan,Layout layout,
                  const Adaptation& options,const Check& check) {
    require(bool(plan.fixed)!=bool(plan.adaptive) && options.times.size()<=12,
            "Use at most 12 interior adaptation times in one transient study.");
    const auto& a=options.control;
    const auto start=plan.fixed?plan.fixed->start:plan.adaptive->start;
    const auto end=plan.fixed?plan.fixed->end:plan.adaptive->end;
    auto begin=start;
    for (double t:options.times) {
        require(t>begin && t<end,"Mesh change times must be strictly increasing inside the interval.");
        begin=t;
    }
    auto stops=options.times;
    stops.push_back(end);
    auto& output=r.solved.solution;
    begin=start;
    const auto steps=plan.fixed?plan.fixed->maxSteps:plan.adaptive->maxSteps;
    // Each segment expands the per-coordinate tolerances to its own DOFs.
    if (plan.adaptive) {
        const auto& last=layout.blocks.back();
        adaptiveTimes(*plan.adaptive,last.offset+last.width);
    }
    Id work=0;
    for (double stop:stops) {
        poll(check);
        if (output.steps>=steps || layout.dofs>a.maxWork-work)
            throw std::length_error("Transient adaptation exceeds the step or work limit.");
        auto segment=plan;
        if (segment.adaptive) {
            auto& time=*segment.adaptive;
            time.start=begin; time.end=stop;
            time.maxSteps=steps-output.steps;
            time.initialStep=std::min(time.initialStep,stop-begin);
            std::erase_if(time.outputTimes,[&](double t){return t<=begin || t>=stop;});
        } else {
            auto& time=*segment.fixed;
            time.start=begin; time.end=stop; time.maxSteps=steps-output.steps;
        }
        auto run=solveHigher({"Transient",{r.component}},st,segment,r.space,check);
        work+=layout.dofs;
        addDiagnostics(r.solved.diagnostics,run.diagnostics);
        if (plan.adaptive && r.solved.diagnostics.eventTimes.size()>plan.adaptive->maxEvents)
            throw std::length_error("Exceeded max_events across mesh changes.");
        auto& part=run.solution;
        output.steps+=part.steps;
        output.iterations+=part.iterations;
        output.backtracks+=part.backtracks;
        require(!part.frames.empty(),"Empty transient segment.");
        if (!output.frames.empty()) {
            // A switch exactly at a mesh checkpoint belongs to the interval
            // that just ended. Keep its post-event diagnostics.
            auto& last=output.frames.back();
            last.values=std::move(part.frames.front().values);
            last.stored=std::move(part.frames.front().stored);
            last.exchange=std::move(part.frames.front().exchange);
            last.iterations+=part.frames.front().iterations;
            last.backtracks+=part.frames.front().backtracks;
        }
        const auto totalFrames=part.frames.size()+output.frames.size()-(output.frames.empty()?0:1);
        if (totalFrames>10000) throw std::length_error("Adapted output exceeds 10000 frames.");
        if (totalFrames>st.limits.maxBytes/(16*layout.dofs+256))
            throw std::length_error("Transient mesh history exceeds memory budget.");
        for (Id j=output.frames.empty()?0:1;j<part.frames.size();++j)
            output.frames.push_back(std::move(part.frames[j]));
        output.final=std::move(part.final);
        r.solved.parameters=run.parameters;
        if (stop==end) break;
        r.component.parameters=run.parameters;
        auto local=a;
        local.adaptive=true;
        auto choice=choose(r,score(r,layout,local,check),local,false);
        Update next(r,layout,st,choice.split,choice.raised,check);
        Layout fine(next.component,st,next.config,a,check);
        next.transferInitial(layout,fine,st,check);
        if (output.frames.size()>st.limits.maxBytes/(16*fine.dofs+256))
            throw std::length_error("Transferred history exceeds memory budget.");
        for (auto& frame:output.frames)
            frame.values=transfer(next.map,layout,fine,frame.values,check);
        plan.initial=output.frames.back().values;
        plan.restarting=true;
        r.changes.push_back({stop,r.component.mesh.cells.size(),next.component.mesh.cells.size(),
                             layout.dofs,fine.dofs,choice.marked});
        layout=std::move(fine);
        r.space=std::move(next.config);
        r.component=std::move(next.component);
        begin=stop;
    }
    score(r,layout,a,check);
}
} // namespace

AdaptiveStudy solveAdaptiveMesh(const Model& model,const SystemStudy& st,const StudyPlan& input,
                                const Adaptation& options,bool compare,const Check& check) {
    poll(check);
    auto a=options.control;
    const bool dual=a.indicator=="goal";
    if (options.hp) a.adaptive=true;
    require(!options.hp || compare,"hp requires a mesh study.");
    require(!compare || options.times.empty(),"Use separate dynamic and whole-interval mesh studies.");
    require(!dual || (compare && !input.fixed && !input.adaptive && a.indicatorFields.empty() &&
            (a.quantity=="mean" || a.quantity=="integral")),
            "Goal marking requires a stationary mean or integral and all fields.");
    auto validation=a;
    if (dual) validation.indicator="combined";
    mesh_detail::validate(validation,st);
    require(!model.name.empty(),"Specify a model name.");
    AdaptiveStudy r;
    r.component=named(model.components,st.component);
    if (r.component.mesh.vertices.size()>st.limits.maxDofs || r.component.mesh.cells.size()>st.limits.maxCells)
        throw std::length_error("Initial mesh exceeds spatial limits.");
    r.space=options.space;
    r.field=a.field.empty()?st.fields.front():a.field;
    r.quantity=a.quantity;
    Layout layout(r.component,st,r.space,a,check);
    if (!options.times.empty()) {
        dynamicStudy(r,st,input,std::move(layout),options,check);
        return r;
    }
    auto plan=input;
    if (layout.dofs>a.maxWork) throw std::length_error("Initial mesh exceeds the work limit.");
    r.solved=solveHigher(model,st,plan,r.space,check);
    if (!compare) return r;
    Id work=layout.dofs;
    Values old;
    r.status="level_limit";
    for (;;) {
        poll(check);
        const auto index=score(r,layout,a,check);
        SpatialLevel level;
        level.cells=r.component.mesh.cells.size();
        level.dofs=layout.dofs;
        level.quantity=metric(r,st,layout,a,check);
        bool pass=compareFields(level,layout,r.solved,old,a,check);
        if (!r.history.empty()) {
            const auto& prev=r.history.back();
            const double scale=std::max(std::abs(prev.quantity),std::abs(level.quantity));
            level.absolute=std::abs(level.quantity-prev.quantity);
            level.relative=scale?level.absolute/scale:0;
            pass=pass && level.absolute<=a.atol+a.rtol*scale;
            if (!a.adaptive && r.history.size()>1 && level.relative>1e-13 && prev.relative>1e-13) {
                level.rateValid=true;
                level.rate=std::log2(prev.absolute)-std::log2(level.absolute);
            }
        }
        r.history.push_back(level);
        auto& hp=r.hp.emplace_back();
        for (const auto& e:layout.blocks[layout.monitor].space.elements)
            ++(e.order==1?hp.linear:hp.quadratic);
        try {
            if (dual) {
                r.goalIndicators.clear();
                goal(r,layout,st,a,hp,work,check);
                pass=pass && std::abs(hp.goal)<=a.atol+a.rtol*std::abs(level.quantity);
            }
            if (pass && r.history.size()>=a.minLevels) {
                r.status="tolerance_reached";
                r.converged=true;
                break;
            }
            if (r.history.size()>=a.levels) break;
            auto choice=choose(r,index,a,options.hp);
            hp.split=choice.split.size();
            hp.raised=choice.promoted;
            r.history.back().marked=choice.marked;
            Update next(r,layout,st,choice.split,choice.raised,check);
            Layout fine(next.component,st,next.config,a,check);
            if (fine.dofs>a.maxWork-work) {r.status="work_limit"; break;}
            next.transferInitial(layout,fine,st,check);
            auto prior=transfer(next.map,layout,fine,state(r.solved),check);
            if (!input.fixed && !input.adaptive) plan.initial=prior;
            else plan.initial=transfer(next.map,layout,fine,plan.initial,check);
            auto solution=solveHigher({model.name,{next.component}},st,plan,next.config,check);
            work+=fine.dofs;
            old=std::move(prior);
            layout=std::move(fine);
            r.space=std::move(next.config);
            r.component=std::move(next.component);
            r.solved=std::move(solution);
        } catch (const std::length_error& e) {
            if (std::string_view(e.what()).find("work limit")!=std::string_view::npos) r.status="work_limit";
            else r.status=mesh_detail::budgetStatus(e);
            break;
        }
    }
    return r;
}
} // namespace penta::mp
