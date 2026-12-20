    // Immutable model steps are lowered to data before numerical assembly.
    motion::Data mpWeakOptions(const MpFields* o,SourceSpan span) {
        if (!o) throw std::invalid_argument("Expected weak study options.");
        motion::Data d;
        for (const auto& [k,v]:*o) {
            if (auto* s=std::get_if<std::string>(&v)) d.text[k]=mpFormula(*s);
            else if (std::holds_alternative<BooleanValue>(v)) d.scalar[k]=mpFlag(o,k.c_str(),false,span)?1.:0.;
            else if (std::holds_alternative<MatrixValue>(v)) {
                auto t=cadTable(v,span);
                if(!t.rows || !t.cols || t.values.size()>100000)
                    throw std::invalid_argument("Expected bounded numeric data for "+k);
                for(double x:t.values) finite(x,span);
                d.tables[k]={std::move(t.values),t.cols};
            } else d.scalar[k]=finite(real(v,span),span);
        }
        return d;
    }
    Value mpWeakSolve(const Value& model,const MpFields* opts,SourceSpan span,const MpFields* saved=nullptr) {
        const auto* root=mpRecord(model,"MPModel-1");
        const auto* steps=recordFields(mpGet(root,"steps"));
        if (!steps || steps->empty() || steps->size()>128) throw std::invalid_argument("Declare the model components.");
        weak::Input input;
        input.model.name=mpText(mpGet(root,"name"));
        input.settings=mpWeakOptions(opts,span);
        if (mpOption(opts,"method")=="petsc")
            input.backend=mpPetscBackend(options_.numericModuleDirectory,options_.cancellation,
                [this,span](std::size_t work){chargeNumericWork(work,span);});
        for (std::size_t i=1;i<=steps->size();++i) {
            const auto* s=recordFields(mpGet(steps,"step"+std::to_string(i)));
            const auto cmd=mpText(mpGet(s,"command")),key=mpText(mpGet(s,"arg1"));
            if(cmd=="mpcomponent") {
                mpStep(s,&input.model,key,span);
                input.declarations.emplace_back();
                continue;
            }
            if (input.model.components.empty()) throw std::invalid_argument("Start with mpcomponent.");
            mpStep(s,&input.model,input.model.components.back().name,span);
            if(cmd=="mpselect" || cmd=="mpparameter") continue;
            if(!mpWeakDeclaration(cmd))
                throw std::invalid_argument(cmd+" is not a weak declaration. Use mpunknown and mpweak, or run mpstudy.");
            weak::Declaration d;
            d.name=cmd; d.field=key;
            d.options=mpWeakOptions(recordFields(mpGet(s,"options")),span);
            if(cmd=="mpessential" || cmd=="mplink" || cmd=="mpweakproduct") d.second=mpText(mpGet(s,"arg2"));
            if(cmd=="mpessential") {
                const auto& v=mpGet(s,"arg3");
                if(std::holds_alternative<std::string>(v)) d.options.text["value"]=mpFormula(v);
                else d.options.scalar["value"]=finite(real(v,span),span);
            }
            if(cmd=="mpweakproduct") {
                d.third=mpText(mpGet(s,"arg3"));
                auto tab=cadTable(mpGet(s,"arg4"),span);
                if(tab.cols!=4 || tab.rows>65536) throw std::invalid_argument("Invalid multiplication table.");
                d.options.tables["products"]={std::move(tab.values),4};
                d.options.scalar["width"]=real(mpGet(s,"width"),span);
            }
            input.declarations.back().push_back(std::move(d));
        }
        if(saved) {
            const auto* all=recordFields(mpGet(saved,"solutions"));
            if(!all || all->empty()) throw std::invalid_argument("Expected complete weak solution.");
            for(const auto& [field,v]:*all)
                input.restart[field]=mpNumbers(mpGet(mpRecord(v,"MPSolution-1"),"values"),span,100000);
        }
        const auto data=weak::run(std::move(input),[this,span]{tick(span);});
        MpFields main,all,common;
        mpMotionFields(common,data.diagnostics,span);
        for(const auto& f:data.fields) {
            MpFields r=common;
            r["format"]=std::string("MPSolution-1");
            r["weak_kind"]=std::string("weak");
            mpMotionFields(r,f,span);
            if(main.empty()) main=r;
            all.emplace(f.text.at("field"),makeRecord(std::move(r),span));
        }
        main.emplace("solutions",makeRecord(std::move(all),span));
        main.emplace("support_model",model);
        main.emplace("study_settings",makeRecord(*opts,span));
        main.emplace("parameter_state",makeRecord({},span));
        return makeRecord(std::move(main),span);
    }
    Value mpWeakResume(const MpFields* saved,const MpFields* opts,SourceSpan span) {
        mpKeys(opts,{"times","end_time"});
        const auto* old=recordFields(mpGet(saved,"study_settings"));
        if(!old || !old->contains("times") || opts->size()!=1)
            throw std::invalid_argument("Continue a weak transient with times or end_time.");
        auto settings=*old;
        const double t=real(mpGet(saved,"time"),span);
        if(auto* e=extraOption(opts,"end_time")) settings["times"]=mpFlowTable({t,real(*e,span)},2,span);
        else {
            const auto& times=mpGet(opts,"times");
            if(mpNumbers(times,span,1001).front()!=t) throw std::invalid_argument("Begin at the accepted time.");
            settings["times"]=times;
        }
        return mpWeakSolve(mpGet(saved,"support_model"),&settings,span,saved);
    }
