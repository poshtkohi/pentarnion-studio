    // The interpreter owns Studio values only. The numerical libraries take
    // owning meshes, SI fields and callbacks without any desktop dependency.
    bool mpIsMotion(const std::string& cmd) {
        return cmd=="mpmotion" || cmd=="mpmovingtransport" || cmd=="mpdynamics" ||
               cmd=="mpale" || cmd=="mpfsi" || cmd=="mpfsibenchmark";
    }
    mp::Component mpMotionComponent(const Value& value,motion::Request& req,bool solid,bool fluid,SourceSpan span) {
        auto* root=mpRecord(value,"MPModel-1");
        auto component=mpText(mpGet(root,"component"));
        auto model=mpRestore(root,component,span);
        const auto& c=mpFlowComponent(model,component);
        if (!solid && !fluid) return c;
        std::string name;
        auto steps=mpComponentSteps(root,component);
        for (auto* s:steps) {
            auto cmd=mpText(mpGet(s,"command"));
            if (cmd=="mpphysics") {
                auto kind=mpText(mpGet(s,"arg1"));
                if (!name.empty() || (solid?kind!="solid_mechanics":!mpIsFlow(kind)))
                    throw std::invalid_argument("Choose one appropriate physics field per moving component.");
                name=mpText(mpGet(s,"arg2"));
            } else if (cmd!="mpcomponent" && cmd!="mpmaterial" && cmd!="mpselect" && cmd!="mpboundary" &&
                       !(solid && cmd=="mpenergy"))
                throw std::invalid_argument("Unsupported moving component declaration: "+cmd);
        }
        if (name.empty()) throw std::invalid_argument("Declare solid_mechanics, creeping_flow or laminar_flow on the active component.");
        for (auto* s:steps) if (mpText(mpGet(s,"command"))=="mpboundary" && mpText(mpGet(s,"arg1"))!=name)
            throw std::invalid_argument("Boundary refers to an undeclared moving field.");
        if (solid) {
            mpSolidInput(req.solid,c,root,component,name,span);
            return c;
        }
        const int d=c.mesh.dimension;
        mp::FlowPlan plan;
        std::set<double> switches;
        std::set<std::string> regions;
        for (auto* s:steps) {
            auto cmd=mpText(mpGet(s,"command")),key=mpText(mpGet(s,"arg1"));
            auto* o=recordFields(mpGet(s,"options"));
            if (!o) throw std::invalid_argument("Invalid flow declarations.");
            if (cmd=="mpmaterial") {
                if (!regions.insert(key).second) throw std::invalid_argument("Duplicate material.");
                mpFluidRegion(req.flow,s,o,span);
            } else if (cmd=="mpphysics") {
                req.flow.stokes=key=="creeping_flow";
                if (auto* v=extraOption(o,"body_force")) req.flow.bodyForce=mpVector(*v,d,span);
                if (auto* v=extraOption(o,"initial_velocity")) {
                    auto volume=mp::domainSupport(c,mp::Entity::Region,"",[&]{tick(span);});
                    auto size=mp::buildSpace(c,volume,2,[&]{tick(span);}).points.size();
                    req.initialVelocity.assign(size,mpVector(*v,d,span));
                }
                auto law=mpFlowVectorLaw(o,d,"force_",span);
                if (law) req.flow.extraForce=[law](std::size_t,const mp::Bary&,const mp::Point& x,double t){return law(x,t);};
            } else if (cmd=="mpboundary") req.flow.boundaries.push_back(mpFlowBoundary(s,d,plan,switches,span));
        }
        return c;
    }
    void mpMotionFields(MpFields& out,const motion::Data& data,SourceSpan span) {
        for (auto& [k,t]:data.tables) if (!t.values.empty()) out[k]=mpFlowTable(t.values,t.cols,span);
        for (auto& [k,x]:data.count) out[k]=I(x);
        for (auto& [k,x]:data.scalar) out[k]=finite(x,span);
        for (auto& [k,x]:data.text) if (!x.empty()) out[k]=x;
    }
    motion::Data mpMotionData(const MpFields* r,SourceSpan span) {
        motion::Data data;
        for (const auto& [k,v]:*r) {
            if (auto* x=std::get_if<std::string>(&v)) data.text[k]=*x;
            else if (auto* i=std::get_if<I>(&v)) data.count[k]=std::size_t(*i);
            else if (auto* a=std::get_if<double>(&v)) data.scalar[k]=*a;
            else if (std::holds_alternative<MatrixValue>(v)) {
                auto t=cadTable(v,span);
                data.tables[k]={std::move(t.values),t.cols};
            }
        }
        return data;
    }
    Value mpMotionSolve(const std::string& cmd,const Value& primary,const Value& secondary,const Value& opts,
                        SourceSpan span,const MpFields* restart=nullptr) {
        auto* o=recordFields(opts);
        if (!o || !mpIsMotion(cmd)) throw std::invalid_argument("Invalid motion study.");
        motion::Request req;
        req.command=cmd;
        if (cmd=="mpfsibenchmark") req.benchmark=mpText(primary);
        else {
            req.primary=mpMotionComponent(primary,req,cmd=="mpdynamics",cmd=="mpale" || cmd=="mpfsi",span);
            if (cmd=="mpfsi") req.structure=mpMotionComponent(secondary,req,true,false,span);
            auto d=req.primary.mesh.dimension;
            if (cmd=="mpmotion" || cmd=="mpmovingtransport" || cmd=="mpale") req.profile=mpFlowVectorLaw(o,d,"",span);
            if (cmd=="mpdynamics") {
                req.displacement=mpFlowVectorLaw(o,d,"initial_",span);
                req.velocity=mpFlowVectorLaw(o,d,"velocity_",span);
            }
        }
        for (auto& [k,v]:*o) {
            if (auto* s=std::get_if<std::string>(&v)) req.text[k]=*s;
            else if (std::holds_alternative<FunctionValue>(v)) req.text[k]=mpFormula(v);
            else if (std::holds_alternative<BooleanValue>(v)) req.data[k]={{mpFlag(o,k.c_str(),false,span)?1.:0.},1};
            else {
                auto t=numericArray(v,span);
                if (t.components!=1 || t.logical || t.values.empty() || t.values.size()>500000)
                    throw std::invalid_argument("Expected bounded real data in '"+k+"'.");
                for (double x:t.values) finite(x,span);
                req.data[k]={std::move(t.values),1};
            }
        }
        if (restart) {
            auto times=mpNumbers(mpGet(restart,"times"),span,120);
            if (times.size()<2) throw std::invalid_argument("Missing restart times.");
            auto last=mpMotionFrame(restart,I(times.size()));
            req.restart=mpMotionData(mpRecord(last,"MPSolution-1"),span);
            if (cmd=="mpale") {
                auto prior=mpMotionFrame(restart,I(times.size()-1));
                auto history=mpMotionData(mpRecord(prior,"MPSolution-1"),span);
                req.restart->scalar["prior_time"]=history.scalar.at("time");
                for (const auto* key:{"velocity","pressure","mesh_displacement"})
                    req.restart->tables[std::string("prior_")+key]=history.tables.at(key);
            }
            if (cmd=="mpmotion" || cmd=="mpmovingtransport")
                req.restart->tables["material_times"]={mpNumbers(mpGet(restart,"material_times"),span,10000)};
        }
        const auto result=motion::run(std::move(req),[&]{tick(span);});
        MpFields frames,main;
        for (const auto& f:result.frames) {
            main={{"format",std::string("MPSolution-1")},{"motion_kind",cmd},{"converged",I(1)}};
            mpMotionFields(main,f,span);
            frames["frame"+std::to_string(frames.size()+1)]=makeRecord(main,span);
        }
        mpMotionFields(main,result.summary,span);
        main["motion_frames"]=makeRecord(std::move(frames),span);
        main["study_settings"]=opts;
        main["support_model"]=primary;
        if (cmd=="mpfsi") main["solid_model"]=secondary;
        return makeRecord(std::move(main),span);
    }
    Value mpMotionFrame(const MpFields* r,I i) {
        if (i<1) throw std::invalid_argument("Frames start at one.");
        const auto& f=mpGet(recordFields(mpGet(r,"motion_frames")),"frame"+std::to_string(i));
        mpRecord(f,"MPSolution-1");
        return f;
    }
    Value mpMotionOperation(const std::string& cmd,const std::vector<Value>& args,const MpFields* o,SourceSpan span) {
        if (!o) throw std::invalid_argument("Expected motion display options.");
        auto* r=mpRecord(args.front(),"MPSolution-1");
        const auto kind=mpText(mpGet(r,"motion_kind"));
        const auto check=[&]{tick(span);};
        if (cmd=="mpframe") return mpMotionFrame(r,integer(args[1],span));
        if (cmd=="mpresume") {
            mpKeys(o,{"times","end_time"});
            auto* saved=recordFields(mpGet(r,"study_settings"));
            if (!saved || !r->contains("times") || mpOption(r,"mode")!="transient")
                throw std::invalid_argument("Resume the full transient history.");
            auto updates=*saved;
            auto times=mpNumbers(mpGet(r,"times"),span,120);
            const auto previous=times.back();
            times={previous};
            if (auto* e=extraOption(o,"end_time")) {
                if (o->contains("times")) throw std::invalid_argument("Choose times or end_time.");
                times.push_back(real(*e,span));
            } else {
                auto more=mpNumbers(mpGet(o,"times"),span,120);
                if (more.front()!=previous) throw std::invalid_argument("Begin at the saved time.");
                times.insert(times.end(),more.begin()+1,more.end());
            }
            updates["times"]=mpFlowTable(times,1,span);
            return mpMotionSolve(kind,mpGet(r,"support_model"),kind=="mpfsi"?mpGet(r,"solid_model"):Value{I(0)},
                makeRecord(std::move(updates),span),span,r);
        }
        if (cmd=="mpbalance" && kind=="mpmovingtransport") return mpGet(r,"balance");
        if (cmd=="mpstreamline" || cmd=="mppathline") {
            if (kind!="mpale" && kind!="mpfsi" && kind!="mpfsibenchmark")
                throw std::invalid_argument("Particle trajectories require a fluid velocity field.");
            mpKeys(o,{"direction","step","max_steps"});
            const auto direction=mpOption(o,"direction","forward");
            if (direction!="forward" && direction!="backward") throw std::invalid_argument("Choose forward or backward.");
            mp::TraceOptions opts{extraReal(o,"step",0,span),mpInteger(o,"max_steps",200,10000,span),direction=="backward"};
            const auto d=mpInteger(r,"dimension",0,3,span);
            auto seeds=cadTable(args.at(1),span);
            auto xyz=mpPointRows(seeds,d,seeds.rows);
            auto sample=[&](const MpFields* frame){
                auto data=mpMotionData(frame,span);
                auto space=motion::restoreSpace(data,"",check);
                auto v=mpPointRows(cadTable(mpGet(frame,"velocity"),span),d,space.points.size());
                return mp::MovingSample{real(mpGet(frame,"time"),span),std::move(space),std::move(v)};
            };
            mp::FlowPaths paths;
            if (cmd=="mpstreamline") {
                auto f=sample(r);
                std::array<mp::FlowSample,1> frames{{{f.time,f.velocity}}};
                paths=mp::traceFlow(f.space,frames,xyz,opts,check);
            } else {
                std::vector<mp::MovingSample> frames;
                std::size_t budget=200000;
                auto times=mpNumbers(mpGet(r,"times"),span,120);
                for (std::size_t j=0;j<times.size();++j) {
                    auto f=mpMotionFrame(r,I(j+1));
                    auto& s=frames.emplace_back(sample(mpRecord(f,"MPSolution-1"))).space;
                    if (s.elements.size()>budget) throw std::length_error("Reduce saved pathline mesh size.");
                    budget-=s.elements.size();
                }
                paths=mp::traceMoving(frames,xyz,opts,check);
            }
            std::vector<double> offsets;
            for (auto i:paths.offsets) offsets.push_back(double(i+1));
            return makeRecord({{"points",mpFlowPoints(paths.points,int(d),span)},{"speed",mpFlowTable(paths.speed,1,span)},
                {"times",mpFlowTable(paths.time,1,span)},{"offsets",mpFlowTable(offsets,1,span)}},span);
        }
        if (cmd!="mpplot" && cmd!="mpslice" && cmd!="mpprobe")
            throw std::invalid_argument("Use mpframe or inspect the saved motion diagnostics.");
        Value selected=I(0);
        if (auto* fr=extraOption(o,"frame")) {
            selected=mpMotionFrame(r,integer(*fr,span));
            r=mpRecord(selected,"MPSolution-1");
        }
        motion::View view;
        view.quantity=mpOption(o,"quantity","values");
        const auto& q=view.quantity;
        if (cmd=="mpplot" && (q=="energy" || q=="quality_history" || q=="work" || q=="convergence")) {
            mpKeys(o,{"quantity"});
            const auto x=cadTable(mpGet(r,"times"),span);
            const auto table=cadTable(mpGet(r,q=="energy"?"energy_history":q=="work"?"work_history":
                                             q=="convergence"?"residual_history":"quality_history"),span);
            const std::vector<std::string> labels=q=="energy"?std::vector<std::string>{"Kinetic (J)","Strain (J)"}:
                q=="work"?std::vector<std::string>{"Fluid (J)","Transferred (J)"}:
                q=="convergence"?std::vector<std::string>{"Interface residual (m)"}:
                std::vector<std::string>{"Minimum Jacobian","Minimum quality"};
            if (x.values.size()!=table.rows || table.cols<labels.size()) throw std::invalid_argument("Invalid diagnostic history.");
            reservePlotPoints(table.values.size(),span);
            auto plot=figureAction(FigureActionKind::Plot,span);
            plot.dimensions=2; plot.axes={-1,-1,-1};
            for (std::size_t j=0;j<labels.size();++j) {
                auto& curve=plot.curves.emplace_back();
                curve.label=labels[j];
                for (std::size_t k=0;k<table.rows;++k) curve.points.push_back({x.values[k],table.values[k*table.cols+j],0.});
            }
            result_.figureActions.push_back(std::move(plot));
            return I(0);
        }
        if (cmd=="mpplot" && (q=="surface" || (q=="values" && mpOption(r,"field")=="surface"))) {
            mpKeys(o,{"quantity","coordinate","frame","show_mesh"});
            auto surface=*r;
            for (auto k:{"points","cells","values"}) surface[k]=mpGet(r,std::string("surface_")+k);
            surface["location"]=std::string("boundary");
            surface["field"]=std::string("surface");
            surface["width"]=I(cadTable(surface.at("values"),span).cols);
            MpFields cfg;
            if (auto* v=extraOption(o,"coordinate")) cfg["coordinate"]=*v;
            mpDisplay(&surface,&cfg,span);
            return I(0);
        }
        if (o->contains("coordinate")) view.coordinate=mpInteger(o,"coordinate",1,64,span);
        if (mpOption(r,"field")=="surface" && q=="values")
            throw std::invalid_argument("Use surface_values for a surface-only study.");
        auto data=mpMotionData(r,span);
        if (cmd=="mpprobe") {
            mpKeys(o,{"quantity","coordinate","frame"});
            auto p=cadTable(args.at(1),span);
            auto out=motion::probe(data,{p.values,p.cols},view,check);
            return mpFlowTable(out.values,out.cols,span);
        }
        mpKeys(o,{"frame","quantity","coordinate","scale","show_mesh","vectors","max_arrows","show_original","plane","position","clip","overlay"});
        view.vectors=mpOption(o,"vectors");
        view.overlay=mpFlag(o,"overlay",true,span);
        auto& opt=view.options;
        opt.scale=extraReal(o,"scale",1,span);
        opt.original=mpFlag(o,"show_original",false,span);
        opt.maxArrows=mpInteger(o,"max_arrows",80,1000,span);
        if (cmd=="mpslice" || o->contains("clip")) {
            const auto plane=mpOption(o,"plane","xy"),clip=mpOption(o,"clip");
            opt.axis=plane=="xy"?2:plane=="xz"?1:plane=="yz"?0:-1;
            opt.position=real(mpGet(o,"position"),span);
            if (cmd=="mpslice" && clip.empty()) opt.section=mp::Section::Cut;
            else if (cmd=="mpplot" && clip=="below") opt.section=mp::Section::Below;
            else if (cmd=="mpplot" && clip=="above") opt.section=mp::Section::Above;
            else throw std::invalid_argument("Use mpslice or clip=above/below.");
        } else if (o->contains("plane") || o->contains("position")) throw std::invalid_argument("Use mpslice or specify clip.");
        std::string unit;
        auto grid=motion::render(data,view,unit,check);
        return mpDrawField(std::move(grid),int(mpInteger(r,"dimension",0,3,span)),q=="values"?mpText(mpGet(r,"field")):q,unit,o,span);
    }
