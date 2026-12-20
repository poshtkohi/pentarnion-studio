    // Replace only named parameter declarations in a private model snapshot.
    // Subsequent solves and a resumed checkpoint see those same values.
    Value mpParameters(const Value& original,const std::string& component,MpFields overrides,SourceSpan span) {
        auto m=*mpRecord(original,"MPModel-1");
        const auto* items=recordFields(mpGet(&m,"steps"));
        if (!items) throw std::invalid_argument("Missing model declarations.");
        auto steps=*items;
        bool active=false;
        for (std::size_t i=1;i<=steps.size();++i) {
            const auto id="step"+std::to_string(i);
            auto* s=recordFields(mpGet(&steps,id));
            const auto cmd=mpText(mpGet(s,"command"));
            const auto key=mpText(mpGet(s,"arg1"));
            if (cmd=="mpcomponent") active=key==component;
            if (active && cmd=="mpparameter" && overrides.contains(key)) {
                auto next=*s;
                next["arg2"]=finite(real(overrides.at(key),span),span);
                steps.at(id)=makeRecord(std::move(next),span);
                overrides.erase(key);
            }
        }
        if (!overrides.empty()) throw std::invalid_argument("Missing mpparameter '"+overrides.begin()->first+"'.");
        m["steps"]=makeRecord(std::move(steps),span);
        return makeRecord(std::move(m),span);
    }

    Value mpResume(const Value& prior,const MpFields* updates,SourceSpan span) {
        const auto* r=mpRecord(prior,"MPSolution-1");
        mpKeys(updates,{"end_time","output_times","step","save_every","max_steps","max_events","max_iterations","max_ic_iterations",
                        "rtol","atol","initial_step","min_step","max_step"});
        const auto component=mpText(mpGet(r,"component"));
        const auto* old=recordFields(mpGet(r,"study_settings"));
        const auto* parameters=recordFields(mpGet(r,"parameter_state"));
        if (!old || !parameters || mpOption(old,"type")!="transient" || !extraOption(updates,"end_time"))
            throw std::invalid_argument("Resume a transient result with a later end_time.");
        auto settings=*old;
        settings.erase("output_times");
        settings["start_time"]=mpGet(r,"time");
        settings["initial_solution"]=prior;
        for (const auto& [k,v]:*updates) settings[k]=v;
        MpFields study{{"field",mpGet(r,"fields")},{"component",component},
            {"model",mpParameters(mpGet(r,"support_model"),component,*parameters,span)},
            {"settings",makeRecord(std::move(settings),span)}};
        return mpSolution(&study,span,true);
    }

    Value mpSweep(const std::vector<Value>& args,const MpFields* o,SourceSpan span) {
        mpKeys(o,{"mode","field","continuation","max_bisections","max_points"});
        const auto names=mpFieldList(mpText(args[1]));
        const auto data=cadTable(args[2],span);
        const auto* study=mpRecord(args[3],"MPStudy-1");
        const auto component=mpText(mpGet(study,"component"));
        if (mpRecord(args[0],"MPModel-1")!=mpRecord(mpGet(study,"model"),"MPModel-1"))
            throw std::invalid_argument("Create the sweep study from this model snapshot.");
        const auto* settings=recordFields(mpGet(study,"settings"));
        if (!settings) throw std::invalid_argument("Invalid study settings.");
        const auto selected=mpOption(o,"field");
        const auto mode=mpOption(o,"mode","cartesian");
        if (mode!="cartesian" && mode!="paired") throw std::invalid_argument("Choose cartesian or paired sweep mode.");
        mp::SweepOptions limits;
        limits.paired=mode=="paired";
        limits.continuation=mpFlag(o,"continuation",false,span);
        limits.maxPoints=mpInteger(o,"max_points",1000,10000,span);
        if (const auto* v=extraOption(o,"max_bisections")) {
            const auto n=integer(*v,span);
            if (n<0 || n>64) throw std::invalid_argument("Use 0..64 continuation bisections.");
            limits.maxBisections=std::size_t(n);
        }
        if (limits.continuation && mpOption(settings,"type")=="transient")
            throw std::invalid_argument("Continuation is for stationary sweeps. Use initial_solution for transients.");
        std::vector<mp::SweepAxis> axes;
        for (const auto& name:names) axes.push_back({name,{}});
        if (names.size()==1 && (data.cols==1 || data.rows==1)) axes[0].values=data.values;
        else {
            if (data.cols!=names.size()) throw std::invalid_argument("Give one column per parameter.");
            for (std::size_t i=0;i<data.values.size();++i) axes[i%data.cols].values.push_back(data.values[i]);
        }
        // Only the latest field arrays are needed for the next Newton guess.
        // Store the small metrics table for all requested parameter points.
        Value last;
        const auto run=[&](const std::vector<double>& point,const std::any* previous) {
            MpFields p,trial=*study;
            for (std::size_t i=0;i<names.size();++i) p.emplace(names[i],point[i]);
            trial["model"]=mpParameters(args[0],component,std::move(p),span);
            if (previous) {
                auto opts=*settings;
                opts["initial_solution"]=last;
                trial["settings"]=makeRecord(std::move(opts),span);
            }
            Value solved;
            try { solved=mpSolution(&trial,span); }
            catch (const std::invalid_argument& error) {
                const std::string_view why=error.what();
                if (why.starts_with("Domain Newton line search") || why.starts_with("Domain Newton iteration"))
                    throw mp::SweepRetry(error.what());
                throw;
            }
            const auto field=mpResult(solved,selected,span);
            const auto* r=mpRecord(field,"MPSolution-1");
            const auto values=cadTable(mpGet(r,"values"),span);
            if (values.cols!=1 || !values.rows) throw std::invalid_argument("Select a scalar sweep field.");
            const auto [lo,hi]=std::minmax_element(values.values.begin(),values.values.end());
            const MpFields empty;
            const double mean=real(mpObserve("mpaverage",{field},&empty,span),span);
            const double source=real(mpGet(r,"integral"),span);
            last=std::move(solved);
            return mp::SweepValue{true,{mean,*lo,*hi,source},sizeof(bool)};
        };
        const auto sweep=mp::sweep(axes,limits,run,[&]{tick(span);});
        auto output=*mpRecord(last,"MPSolution-1");
        std::vector<double> params,table;
        for (const auto& p:sweep.points) params.insert(params.end(),p.begin(),p.end());
        for (const auto& s:sweep.results) table.insert(table.end(),s.metrics.begin(),s.metrics.end());
        output["parameters"]=numericResult(params,sweep.points.size(),axes.size(),1,span);
        output["table"]=numericResult(table,sweep.points.size(),4,1,span);
        output["attempts"]=I(sweep.attempts);
        output["bisections"]=I(sweep.bisections);
        return makeRecord(std::move(output),span);
    }

    void mpDiagnosticPlot(const MpFields* r,const std::string& quantity,SourceSpan span) {
        const char* key=quantity=="timestep"?"timesteps":quantity=="error"?"errors":
                        quantity=="iterations"?"iterations_per_step":quantity=="order"?"orders":nullptr;
        if (!key || !extraOption(r,"step_times"))
            throw std::invalid_argument("Use timestep, error, order or iterations on an adaptive BDF solution.");
        const auto x=cadTable(mpGet(r,"step_times"),span),y=cadTable(mpGet(r,key),span);
        if (x.values.empty() || x.values.size()!=y.values.size())
            throw std::invalid_argument("Inconsistent step diagnostics.");
        reservePlotPoints(x.values.size(),span);
        auto action=figureAction(FigureActionKind::Plot,span);
        action.dimensions=2;
        action.axes={-1,-1,-1};
        PlotCurve curve;
        curve.label=quantity=="timestep"?"Time step (s)":quantity=="error"?"Weighted local error":
                    quantity=="iterations"?"Nonlinear iterations":"BDF order";
        for (std::size_t i=0;i<x.values.size();++i)
            curve.points.push_back({x.values[i],y.values[i],0.});
        action.curves.push_back(std::move(curve));
        result_.figureActions.push_back(std::move(action));
    }
