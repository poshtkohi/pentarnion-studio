// Included in interfaces.cpp to keep the assembly and its private mesh
// layout in one translation unit. No interpreter or GUI state is retained.
#ifdef PENTA_MP_WITH_IDAS
namespace {
StudyResult integrateDomains(Component& c,const SystemStudy& st,const StudyPlan& plan,const Check& check,
                             const Discretization* higher=nullptr) {
    auto settings=*plan.adaptive;
    StudyResult result;
    AdaptiveProblem problem;
    problem.check=check;
    // The domain engine compiles one snapshot of the coefficients. Events
    // replace it atomically, leaving connectivity and the DOF mask unchanged.
    std::unique_ptr<Engine> engine;
    auto prepare=[&] {
        TimeOptions interval;
        interval.start=settings.start;
        interval.end=settings.end;
        interval.step=interval.end-interval.start;
        auto next=std::make_unique<Engine>(c,st,interval,check);
        next->higher=higher;
        next->prepare();
        if (engine) need(next->size==engine->size && next->fixed==engine->fixed,
                         "A parameter event cannot change the topology.");
        engine=std::move(next);
    };
    prepare();
    engine->seed(plan.initial);
    engine->checkConstraints();
    const auto n=engine->size;
    if (settings.atol.size()==engine->count && settings.atol.size()>1) {
        auto tolerances=std::move(settings.atol);
        settings.atol.clear();
        for (Id j=0;j<engine->count;++j)
            settings.atol.insert(settings.atol.end(),engine->blocks[j].mass.size(),tolerances[j]);
    }
    const auto samples=adaptiveTimes(settings,n);
    const auto storage=sizeof(double)*n+256+96*engine->count;
    engine->budget(samples.size()-2,storage);
    settings.maxBytes=std::min(settings.maxBytes,engine->bytes);
    result.solution.frames.reserve(samples.size());
    problem.initial.assign(engine->x.data(),engine->x.data()+n);
    problem.differential.resize(n);
    for (const auto& b:engine->blocks) for (Id i=0;i<b.mass.size();++i)
        problem.differential[b.offset+i]=!engine->fixed[b.offset+i] && b.mass[i]>0;

    // Prescribed values are algebraic rows y_i-g_i(t). Eliminate those
    // columns in free rows exactly as for the fixed-step Newton matrix.
    auto update=[&](double t,StateView y) {
        engine->now=t;
        std::copy(y.begin(),y.end(),engine->x.data());
        engine->jacobian=false;
        engine->prescribe();
    };
    problem.residual=[&](double t,StateView y,StateView yp,std::span<double> r) {
        update(t,y);
        engine->assemble(false,false,yp);
        for (Id i=0;i<n;++i)
            r[i]=engine->fixed[i]?y[i]-engine->x[i]:engine->residual[i];
    };
    problem.jacobian=[&](double t,StateView y,StateView yp,double cj,const EmitEntry& emit) {
        update(t,y);
        engine->assemble(true,false,yp,cj);
        for (const auto& e:engine->entries) emit(e.row(),e.col(),e.value());
    };
    problem.frame=[&](double t,StateView y,StateView yp) {
        update(t,y);
        const bool last=t==settings.end;
        engine->save(last,yp);
        result.solution.frames.push_back(std::move(engine->result.frames.back()));
        engine->result.frames.clear();
        if (last) result.solution.final=std::move(engine->out);
    };
    for (const auto& rule:plan.events) {
        const auto& parameter=named(c.parameters,rule.parameter);
        const Id param=&parameter-c.parameters.data();
        finite(rule.value);
        finite(rule.threshold);
        TimeEvent event;
        event.name=rule.name;
        event.time=rule.time;
        event.period=rule.period;
        event.direction=rule.direction;
        event.skipStart=plan.restarting;
        if (!rule.field.empty()) {
            const auto j=engine->fieldId(rule.field);
            event.root=[&,j,target=rule.threshold](double,StateView y) {
                const auto& block=engine->blocks[j];
                long double sum=0;
                const auto& weights=block.space?block.space->weights:block.support->weights;
                for (Id i=0;i<block.mass.size();++i)
                    sum+=weights[i]*y[block.offset+i];
                return double(sum/(block.space?block.space->measure:block.support->measure))-target;
            };
        }
        event.action=[&,param,value=rule.value](double) {
            if (c.parameters[param].value==value) return;
            c.parameters[param].value=value;
            prepare();
        };
        problem.events.push_back(std::move(event));
    }
    auto& report=result.diagnostics;
    report=solveAdaptive(problem,settings);
    auto& solution=result.solution;
    need(solution.frames.size()==samples.size() && solution.final.fields.size()==engine->count,
         "Incomplete adaptive solution.");
    solution.steps=report.times.size();
    Id k=0;
    for (auto& frame:solution.frames) {
        while (k<report.times.size() && report.times[k]<=frame.time) {
            frame.iterations+=Id(report.iterations.at(k));
            ++k;
        }
        solution.iterations+=frame.iterations;
    }
    solution.final.iterations=solution.iterations;
    for (const auto& f:solution.final.fields) solution.final.history.push_back(f.residual);
    result.parameters=c.parameters;
    return result;
}
} // namespace
#endif

namespace {
// Translate user field orders into one independent space per real coordinate.
// An empty local list for a field means a uniform order for that field.
Discretization expandedOrders(const Component& c,const SystemStudy& st,const Discretization& config) {
    const auto n=st.fields.size();
    need((config.orders.empty() || config.orders.size()==n) &&
         (config.localOrders.empty() || config.localOrders.size()==n),
         "Provide one approximation order per declared study field.");
    Discretization expanded;
    need(config.quadrature==0 || (config.quadrature>=4 && config.quadrature<=12),
         "Select automatic quadrature or degree 4 through 12.");
    expanded.quadrature=config.quadrature;
    for (Id j=0;j<n;++j) {
        const int order=config.orders.empty()?1:config.orders[j];
        need(order==1 || order==2,"Field order must be 1 or 2.");
        const auto& f=named(c.fields,st.fields[j]);
        const bool local=!config.localOrders.empty() && !config.localOrders[j].empty();
        if (local) need(config.localOrders[j].size()<=std::max({c.mesh.cells.size(),c.mesh.boundary.size(),
                          c.mesh.interfaces.size()}),"Too many local orders.");
        for (Id i=0;i<f.width;++i) {
            if (local) expanded.localOrders.push_back(config.localOrders[j]);
            else expanded.localOrders.push_back({order});
        }
    }
    return expanded;
}
StudyResult runStudy(const Model& model,const SystemStudy& st,const StudyPlan& plan,const Check& check,
                     const Discretization* config) {
    need(!model.name.empty(),"Missing study model name.");
    need(!(plan.fixed && plan.adaptive),"Use one time integration method.");
    need(plan.events.empty() || plan.adaptive,"Events require adaptive BDF integration.");
    if (check) check();
    const auto& raw=named(model.components,st.component);
    if (raw.mesh.cells.size()>st.limits.maxCells || raw.mesh.vertices.size()>st.limits.maxBytes/sizeof(Point))
        throw std::length_error("Domain cell or memory budget exceeded.");
    auto data=expandCoordinates(raw,st);
    const auto options=config?expandedOrders(raw,st,*config):Discretization{};
    const auto* higher=config?&options:nullptr;
    if (plan.adaptive) {
#ifdef PENTA_MP_WITH_IDAS
        return integrateDomains(data.component,data.study,plan,check,higher);
#else
        throw std::invalid_argument("Adaptive integration requires PENTA_MP_WITH_IDAS.");
#endif
    }
    StudyResult result;
    Engine engine(data.component,data.study,plan.fixed,check);
    engine.higher=higher;
    result.solution=engine.run(plan.initial,plan.restarting);
    result.parameters=data.component.parameters;
    return result;
}
} // namespace

StudyResult solveStudy(const Model& model,const SystemStudy& st,const StudyPlan& plan,const Check& check) {
    return runStudy(model,st,plan,check,nullptr);
}

StudyResult solveHigher(const Model& model,const SystemStudy& st,const StudyPlan& plan,
                        const Discretization& config,const Check& check) {
    return runStudy(model,st,plan,check,&config);
}

StationaryLinearization linearizeHigher(const Model& model,const SystemStudy& st,const Discretization& config,
                                       const std::vector<std::vector<double>>& values,const EmitEntry& emit,
                                       const Check& check) {
    need(!model.name.empty() && !values.empty(),"Supply a model and comparison state.");
    if (check) check();
    const auto& raw=named(model.components,st.component);
    if (raw.mesh.cells.size()>st.limits.maxCells || raw.mesh.vertices.size()>st.limits.maxBytes/sizeof(Point))
        throw std::length_error("Domain cell or memory budget exceeded.");
    const auto data=expandCoordinates(raw,st);
    const auto options=expandedOrders(raw,st,config);
    Engine engine(data.component,data.study,std::nullopt,check);
    engine.higher=&options;
    engine.prepare();
    engine.seed(values);
    engine.assemble(bool(emit));
    StationaryLinearization out;
    out.fixed=engine.fixed;
    out.state.assign(engine.x.data(),engine.x.data()+engine.size);
    out.residual.resize(engine.size);
    for (Id i=0;i<engine.size;++i) out.residual[i]=out.fixed[i]?0.:engine.residual[i];
    if (emit) for (Id i=0;i<engine.entries.size();++i) {
        poll(check,i);
        const auto& e=engine.entries[i];
        emit(e.row(),e.col(),e.value());
    }
    return out;
}
