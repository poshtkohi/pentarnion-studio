    // Fluid studies share the ordinary declaration snapshots and the native
    // component geometry. The mixed velocity/pressure pair is one field.
    using MpSteps=std::vector<const MpFields*>;
    bool mpIsFlow(const std::string& kind) {
        return kind=="laminar_flow" || kind=="creeping_flow";
    }
    bool mpIsTransport(const std::string& kind) {
        return kind=="heat_transfer" || kind=="transport_diluted_species" || kind=="algebra_transport";
    }
    std::string mpFlowName(const MpFields* root,const std::string& comp,const std::string& fields) {
        auto names=mpFieldList(fields);
        std::string found;
        for (auto* s:mpComponentSteps(root,comp)) {
            if (mpText(mpGet(s,"command"))!="mpphysics" || !mpIsFlow(mpText(mpGet(s,"arg1")))) continue;
            auto name=mpText(mpGet(s,"arg2"));
            if (std::find(names.begin(),names.end(),name)==names.end()) continue;
            if (!found.empty()) throw std::invalid_argument("Choose only one fluid velocity and pressure pair.");
            found=name;
        }
        return found;
    }
    bool mpFlowDeclaration(const MpFields* root,const std::string& comp,const std::string& command,const std::string& key) {
        bool flow=false,field=false;
        for (const auto* s:mpComponentSteps(root,comp)) {
            if (mpText(mpGet(s,"command"))!="mpphysics") continue;
            auto kind=mpText(mpGet(s,"arg1"));
            flow=flow || mpIsFlow(kind);
            if (mpText(mpGet(s,"arg2"))==key && (mpIsFlow(kind) || mpIsTransport(kind))) field=true;
        }
        return flow && (command=="mpboundary"?field:mpIsTransport(key));
    }
    mp::FlowPlan mpFlowSettings(const MpFields* o,SourceSpan span) {
        mpKeys(o,{"component","solver","method","type","max_iterations","max_linear_iterations","tolerance",
                  "max_dofs","max_elements","max_bytes","grad_div","quadrature","continuation","times","step",
                  "adaptive","relative_tolerance","absolute_tolerance","scheme","max_steps","events","coupling","order"});
        mp::FlowPlan p;
        auto& m=p.momentum;
        m.solver=mpOption(o,"solver","auto");
        m.method=mpOption(o,"method","newton");
        m.tolerance=extraReal(o,"tolerance",1.e-8,span);
        m.gradDiv=extraReal(o,"grad_div",0,span);
        if (mpInteger(o,"order",2,2,span)!=2) throw std::invalid_argument("Flow requires P2 velocity and P1 pressure.");
        if (extraOption(o,"quadrature")) m.quadrature=int(mpInteger(o,"quadrature",5,12,span));
        m.continuation=mpInteger(o,"continuation",1,100,span);
        m.maxNewton=mpInteger(o,"max_iterations",30,1000,span);
        m.limits.maxIterations=mpInteger(o,"max_linear_iterations",5000,100000,span);
        m.limits.maxDofs=mpInteger(o,"max_dofs",100000,100000,span);
        m.limits.maxCells=mpInteger(o,"max_elements",100000,100000,span);
        m.limits.maxBytes=mpInteger(o,"max_bytes",536870912,536870912,span);
        auto type=mpOption(o,"type","stationary");
        if (type=="transient") {
            p.times=mpNumbers(mpGet(o,"times"),span,120);
            if (auto* v=extraOption(o,"events")) p.events=mpNumbers(*v,span,10000);
            p.maxSteps=mpInteger(o,"max_steps",10000,100000,span);
            p.step=extraReal(o,"step",0,span);
            p.rtol=extraReal(o,"relative_tolerance",.001,span);
            p.atol=extraReal(o,"absolute_tolerance",1.e-7,span);
            p.adaptive=mpFlag(o,"adaptive",false,span);
            auto scheme=mpOption(o,"scheme","bdf2");
            if (scheme!="be" && scheme!="backward_euler" && scheme!="bdf2")
                throw std::invalid_argument("Choose be or bdf2.");
            p.bdf2=scheme=="bdf2";
        } else {
            if (type!="stationary") throw std::invalid_argument("Choose stationary or transient flow.");
            for (auto label:{"times","step","events","adaptive","scheme","max_steps","relative_tolerance","absolute_tolerance"})
                if (extraOption(o,label)) throw std::invalid_argument("Use time controls on transient flow only.");
        }
        return p;
    }
    mp::FlowScalarLaw mpFluidLaw(const Value& v,SourceSpan span) {
        if (std::holds_alternative<std::string>(v) || std::holds_alternative<FunctionValue>(v)) {
            mp::Expression fn(mpFormula(v),{"x","y","z","t"});
            return [fn](const mp::Point& x,double t) {
                return fn.evaluate(std::array<double,4>{x[0],x[1],x[2],t});
            };
        }
        return [q=finite(real(v,span),span)](const mp::Point&,double){return q;};
    }
    mp::FlowVectorLaw mpFlowVectorLaw(const MpFields* o,int d,std::string prefix,SourceSpan span) {
        std::array<mp::FlowScalarLaw,3> laws;
        bool any=false;
        for (int j=0;j<3;++j) if (auto* v=extraOption(o,(prefix+char('x'+j)).c_str())) {
            if (j>=d) throw std::invalid_argument("Cannot specify a z component for planar flow.");
            laws[j]=mpFluidLaw(*v,span); any=true;
        }
        if (!any) return {};
        return [laws](const mp::Point& p,double t) {
            mp::Point v{};
            for (int j=0;j<3;++j) if (laws[j]) v[j]=laws[j](p,t);
            return v;
        };
    }
    mp::FlowBoundary mpFlowBoundary(const MpFields* step,int d,mp::FlowPlan& plan,
                                    std::set<double>& switches,SourceSpan span) {
        mp::FlowBoundary b;
        b.selection=mpText(mpGet(step,"arg2"));
        b.type=mpText(mpGet(step,"arg3"));
        auto* o=recordFields(mpGet(step,"options"));
        if (b.type=="periodic") {mpKeys(o,{"paired"}); b.paired=mpText(mpGet(o,"paired"));}
        else if (b.type=="velocity" || b.type=="traction") {
            if (auto* v=extraOption(o,"value")) {
                mpKeys(o,{"value","switch_times","factors"}); b.value=mpVector(*v,d,span);
            } else {
                mpKeys(o,{"x","y","z","switch_times","factors"}); b.profile=mpFlowVectorLaw(o,d,"",span);
                if (!b.profile) throw std::invalid_argument("Supply a velocity or traction vector.");
            }
        } else if (b.type=="flow_rate") {
            mpKeys(o,{"value"}); b.value[0]=real(mpGet(o,"value"),span);
        } else if (b.type=="pressure" || b.type=="normal_pressure") {
            mpKeys(o,{"value","switch_times","factors"});
            auto law=mpFluidLaw(mpGet(o,"value"),span);
            b.profile=[law](const mp::Point& x,double t){return mp::Point{law(x,t),0,0};};
        } else mpKeys(o,{});
        if (extraOption(o,"switch_times") || extraOption(o,"factors")) {
            if (plan.times.empty()) throw std::invalid_argument("Boundary schedules require a transient study.");
            auto times=mpNumbers(mpGet(o,"switch_times"),span,10000);
            auto factors=mpNumbers(mpGet(o,"factors"),span,10001);
            if (times.size()+1!=factors.size() || !std::is_sorted(times.begin(),times.end()) ||
                std::adjacent_find(times.begin(),times.end())!=times.end())
                throw std::invalid_argument("Supply increasing switch_times and one factor per interval.");
            for (double time:times) if (time>plan.times.front() && time<plan.times.back()) switches.insert(time);
            if (switches.size()>10000) throw std::length_error("Too many flow events.");
            // Apply the old load through the end of the interval. After
            // the event the integrator discards its multistep history.
            b.profile=[base=std::move(b.profile),value=b.value,times=std::move(times),factors=std::move(factors)]
                (const mp::Point& x,double t) {
                    auto v=base?base(x,t):value;
                    auto factor=factors[std::lower_bound(times.begin(),times.end(),t)-times.begin()];
                    for (auto& a:v) a*=factor;
                    return v;
                };
        }
        return b;
    }
    // Physical force on the solid, evaluated by the fluid solver. The
    // boundary projection preserves the resultant across distinct meshes.
    void mpApplyFluidLoad(mp::SolidStudy& study,const mp::Component& target,const MpFields* step,SourceSpan span) {
        auto* opts=recordFields(mpGet(step,"options"));
        auto* src=mpRecord(mpGet(opts,"solution"),"MPSolution-1");
        if (!mpIsFlow(mpOption(src,"flow_kind")) || mpText(mpGet(src,"field"))!=mpText(mpGet(step,"arg2")))
            throw std::invalid_argument("Select the named fluid solution for fluid_load.");
        auto comp=mpText(mpGet(src,"component"));
        auto model=mpRestore(mpRecord(mpGet(src,"support_model"),"MPModel-1"),comp,span);
        const auto& fluid=mpFlowComponent(model,comp);
        auto forces=mpPointRows(cadTable(mpGet(src,"force"),span),fluid.mesh.dimension,fluid.mesh.boundary.size());
        auto v=mp::projectFluidLoad(fluid,mpText(mpGet(opts,"from_boundary")),forces,target,
            mpText(mpGet(opts,"to_boundary")),study.order,[&]{tick(span);});
        if (study.nodalLoads.empty()) study.nodalLoads=std::move(v);
        else for (std::size_t n=0;n<v.size();++n)
            for (int a=0;a<3;++a) study.nodalLoads.at(n)[a]+=v[n][a];
    }
    const mp::Component& mpFlowComponent(const mp::Model& model,const std::string& name) {
        for (auto& c:model.components) if (c.name==name) return c;
        throw std::invalid_argument("Missing fluid component.");
    }
    struct MpScalarGroup {
        std::string name,kind,unit,algebra;
        std::size_t start=0,width=1;
        std::vector<std::string> boundaries;
    };
    void mpFlowScalar(mp::FlowPlan& p,const mp::Component& c,const MpSteps& steps,
                      MpScalarGroup& group,const MpFields* o,SourceSpan span) {
        const bool heat=group.kind=="heat_transfer";
        const bool algebra=group.kind=="algebra_transport";
        group.start=p.scalars.size();
        group.unit=heat?"K":algebra?mpOption(o,"unit","1"):"mol/m^3";
        if (heat) mpKeys(o,{"conductivity","capacity","initial","source","decay","stabilize"});
        else if (algebra) {
            mpKeys(o,{"diffusivity","algebra","width","initial","unit","source","decay","stabilize"});
            group.width=mpInteger(o,"width",0,16,span);
            group.algebra=mpText(mpGet(o,"algebra"));
        } else mpKeys(o,{"diffusivity","initial","source","decay","stabilize","drift","mobility","potential"});
        if (group.start+group.width>16) throw std::invalid_argument("Transport supports up to 16 real coordinates.");
        const auto d=c.mesh.dimension;
        for (std::size_t j=0;j<group.width;++j) {
            auto coordinate=[&](const MpFields* settings,const char* key) {
                const auto* v=extraOption(settings,key);
                if (!v) return 0.;
                auto a=mpNumbers(*v,span,16);
                if (a.size()!=group.width && a.size()!=1) throw std::invalid_argument("Transport coordinate count mismatch.");
                return a.size()==1?a[0]:a[j];
            };
            auto& input=p.scalars.emplace_back();
            input.initial=coordinate(o,"initial");
            auto& law=input.law;
            law.limits=p.momentum.limits;
            law.capacity=heat?real(mpGet(o,"capacity"),span):1.;
            law.diffusion=real(mpGet(o,heat?"conductivity":"diffusivity"),span);
            law.stabilize=mpFlag(o,"stabilize",true,span);
            law.source=coordinate(o,"source"); law.decay=coordinate(o,"decay");
            if (auto* v=extraOption(o,"drift")) law.drift=mpVector(*v,d,span);
            law.mobility=extraReal(o,"mobility",0,span);
            if (auto* v=extraOption(o,"potential")) law.potential=mpPotential(c,*v,span);
            for (auto* step:steps) {
                if (mpText(mpGet(step,"command"))!="mpboundary" || mpText(mpGet(step,"arg1"))!=group.name) continue;
                auto* settings=recordFields(mpGet(step,"options"));
                auto& bc=law.boundaries.emplace_back();
                auto label=mpText(mpGet(step,"arg2"));
                if (j==0) group.boundaries.push_back(label);
                bc.type=mpText(mpGet(step,"arg3"));
                auto boundary=mp::domainSupport(c,mp::Entity::Boundary,label,[&]{tick(span);});
                for (const auto& e:boundary.elements) bc.facets.push_back(e.parent);
                if (bc.type=="outlet" || bc.type=="insulated") {mpKeys(settings,{}); continue;}
                if (bc.type=="robin") {
                    mpKeys(settings,{"value","coefficient"});
                    bc.coefficient=real(mpGet(settings,"coefficient"),span);
                } else mpKeys(settings,{"value"});
                const auto& value=mpGet(settings,"value");
                if (std::holds_alternative<std::string>(value)) {
                    input.profiles.resize(law.boundaries.size());
                    input.profiles.back()=mpFluidLaw(value,span);
                } else bc.value=coordinate(settings,"value");
            }
        }
    }
    std::vector<double> mpPotential(const mp::Component& c,const Value& v,SourceSpan span) {
        const auto* r=mpRecord(v,"MPSolution-1");
        auto space=mpVolumeSpace(r,c,span);
        if (mpText(mpGet(r,"unit"))!="V" || real(mpGet(r,"width"),span)!=1)
            throw std::invalid_argument("Supply a scalar potential in volts on the fluid mesh.");
        auto values=cadTable(mpGet(r,"values"),span);
        auto dom=mp::domainSupport(c,mp::Entity::Region,"",[&]{tick(span);});
        std::vector<double> potential;
        for (auto vertex:dom.vertices) potential.push_back(values.values.at(space.domain.local.at(vertex)));
        return potential;
    }
    void mpFluidRegion(mp::FlowStudy& m,const MpFields* s,const MpFields* o,SourceSpan span) {
        mpKeys(o,{"density","dynamic_viscosity","rheology","index","time_constant","infinite_viscosity","yield_stress","regularization"});
        auto& r=m.regions.emplace_back();
        r.selection=mpText(mpGet(s,"arg2"));
        r.density=real(mpGet(o,"density"),span);
        const auto& mu=mpGet(o,"dynamic_viscosity");
        if (std::holds_alternative<std::string>(mu)) r.viscosityLaw=mpFluidLaw(mu,span);
        else r.viscosity=real(mu,span);
        r.rheology=mpOption(o,"rheology","newtonian");
        r.index=extraReal(o,"index",1,span);
        r.timeConstant=extraReal(o,"time_constant",1,span);
        r.infiniteViscosity=extraReal(o,"infinite_viscosity",0,span);
        r.yieldStress=extraReal(o,"yield_stress",0,span);
        r.regularization=extraReal(o,"regularization",1e-6,span);
    }
    Value mpFlowSolve(const MpFields* record,const std::string& name,SourceSpan span,const MpFields* restart=nullptr) {
        const auto check=[&]{tick(span);};
        auto comp=mpText(mpGet(record,"component")),fields=mpText(mpGet(record,"field"));
        auto names=mpFieldList(fields);
        const auto& modelValue=mpGet(record,"model");
        const auto* root=mpRecord(modelValue,"MPModel-1");
        auto model=mpRestore(root,comp,span);
        const auto& c=mpFlowComponent(model,comp);
        const int d=c.mesh.dimension;
        auto* settings=recordFields(mpGet(record,"settings"));
        auto plan=mpFlowSettings(settings,span);
        auto& m=plan.momentum;
        const auto steps=mpComponentSteps(root,comp);
        const auto volume=mp::domainSupport(c,mp::Entity::Region,"",check);
        const auto space=mp::buildSpace(c,volume,2,check);
        std::vector<MpScalarGroup> groups;
        std::map<std::string,const MpFields*> physics;
        std::map<std::string,std::string> transport;
        std::set<std::string> material;
        std::set<double> switches;
        const MpFields* buoyancy=nullptr;
        const MpFields* electric=nullptr;
        for (auto* s:steps) {
            auto cmd=mpText(mpGet(s,"command")),key=mpText(mpGet(s,"arg1"));
            auto* o=recordFields(mpGet(s,"options"));
            if (!o) throw std::invalid_argument("Expected flow options.");
            if (cmd=="mpmaterial") {
                if (!material.insert(key).second) throw std::invalid_argument("Duplicate fluid material.");
                mpFluidRegion(m,s,o,span);
            } else if (cmd=="mpphysics") {
                auto field=mpText(mpGet(s,"arg2"));
                if (!physics.emplace(field,s).second) throw std::invalid_argument("Repeated physics field '"+field+"'.");
                if (field!=name) continue;
                if (auto* v=extraOption(o,"body_force")) m.bodyForce=mpVector(*v,d,span);
                if (auto* v=extraOption(o,"initial_velocity")) plan.initial.velocity.assign(space.points.size(),mpVector(*v,d,span));
                auto law=mpFlowVectorLaw(o,d,"force_",span);
                if (law) m.extraForce=[law](std::size_t,const mp::Bary&,const mp::Point& x,double t){return law(x,t);};
                m.stokes=key=="creeping_flow";
            } else if (cmd=="mpboundary" && key==name) m.boundaries.push_back(mpFlowBoundary(s,d,plan,switches,span));
            else if (cmd=="mpcoupling") {
                auto from=mpText(mpGet(s,"arg2")),to=mpText(mpGet(s,"arg3"));
                if (key=="fluid_transport" && from==name) {
                    if (!transport.emplace(to,from).second) throw std::invalid_argument("Duplicate transport coupling.");
                } else if (key=="buoyancy" && to==name) {
                    if (buoyancy) throw std::invalid_argument("Duplicate buoyancy coupling.");
                    buoyancy=s;
                } else if (key=="electric_force" && to==name) {
                    if (electric) throw std::invalid_argument("Duplicate electric force.");
                    electric=s;
                }
            } else if (cmd=="mpevent") throw std::invalid_argument("Use flow study events for scheduled changes.");
            else if (cmd=="mpequation" || cmd=="mpreaction" || cmd=="mpkinetics" || cmd=="mptransfer" || cmd=="mpexchange" || cmd=="mpinterface" || cmd=="mpcouple")
                throw std::invalid_argument("Use transport coefficients and wall exchange for fixed-grid fluid studies.");
        }
        if (!switches.empty()) {
            if (!std::is_sorted(plan.events.begin(),plan.events.end()) ||
                std::adjacent_find(plan.events.begin(),plan.events.end())!=plan.events.end())
                throw std::invalid_argument("Supply strictly increasing event times.");
            switches.insert(plan.events.begin(),plan.events.end());
            plan.events.assign(switches.begin(),switches.end());
        }
        const auto kind=mpText(mpGet(physics.at(name),"arg1"));
        for (auto& f:names) if (f!=name) {
            if (!physics.contains(f) || !transport.contains(f))
                throw std::invalid_argument("Connect each transported field to the flow with fluid_transport.");
            auto* decl=physics.at(f);
            auto& group=groups.emplace_back();
            group.name=f; group.kind=mpText(mpGet(decl,"arg1"));
            if (!mpIsTransport(group.kind)) throw std::invalid_argument("Choose heat, species or algebra transport.");
            mpFlowScalar(plan,c,steps,group,recordFields(mpGet(decl,"options")),span);
        }
        for (auto* step:steps) if (mpText(mpGet(step,"command"))=="mpboundary" && !physics.contains(mpText(mpGet(step,"arg1"))))
            throw std::invalid_argument("Boundary refers to an undeclared fluid field.");
        if (buoyancy) {
            auto from=mpText(mpGet(buoyancy,"arg2"));
            auto* o=recordFields(mpGet(buoyancy,"options"));
            auto g=std::find_if(groups.begin(),groups.end(),[&](auto& r){return r.name==from && r.kind=="heat_transfer";});
            if (g==groups.end() || m.regions.empty()) throw std::invalid_argument("Buoyancy requires transported heat and a reference density.");
            auto& b=plan.buoyancy.emplace();
            b.temperature=g->start;
            b.gravity=mpVector(mpGet(o,"gravity"),d,span);
            b.density=extraReal(o,"density",m.regions.front().density,span);
            b.beta=real(mpGet(o,"beta"),span);
            b.reference=real(mpGet(o,"reference_temperature"),span);
            b.relaxation=extraReal(o,"relaxation",.65,span);
            const auto strategy=mpOption(settings,"coupling","monolithic");
            if (strategy!="monolithic" && strategy!="segregated") throw std::invalid_argument("Choose monolithic or segregated.");
            b.monolithic=strategy=="monolithic";
        } else if (extraOption(settings,"coupling") && mpOption(settings,"coupling")!="sequential")
            throw std::invalid_argument("Only buoyancy uses two-way coupling.");
        if (electric) {
            auto* o=recordFields(mpGet(electric,"options"));
            const auto& v=mpGet(o,"solution");
            if (mpText(mpGet(mpRecord(v,"MPSolution-1"),"field"))!=mpText(mpGet(electric,"arg2")))
                throw std::invalid_argument("Electric force field and potential do not match.");
            auto voltage=mpPotential(c,v,span);
            double charge=real(mpGet(o,"charge_density"),span);
            m.extraForce=[&space,charge,voltage=std::move(voltage),base=m.extraForce]
                (std::size_t row,const mp::Bary& bary,const mp::Point& x,double t){
                auto f=base?base(row,bary,x,t):mp::Point{};
                const auto& e=space.elements.at(row);
                auto q=mp::mapGeometry(e.geometry,bary);
                for (int i=0;i<space.domain.corners;++i) for (int j=0;j<space.domain.dimension;++j)
                    f[j]-=charge*voltage.at(e.nodes[i])*q.gradients[i][j];
                return f;
            };
        }
        if (restart) {
            if (plan.times.empty() || plan.times.front()!=real(mpGet(restart,"time"),span))
                throw std::invalid_argument("Restart times must begin at the saved time.");
            mpVolumeSpace(restart,c,span);
            plan.initial.velocity=mpPointRows(cadTable(mpGet(restart,"values"),span),d,space.points.size());
            plan.initial.pressure=mpNumbers(mpGet(restart,"pressure"),span,volume.points.size());
            auto* data=recordFields(mpGet(restart,"solutions"));
            for (const auto& g:groups) {
                const auto* scalar=mpRecord(mpGet(data,g.name),"MPSolution-1");
                auto a=cadTable(mpGet(scalar,"values"),span);
                if (a.cols!=g.width || a.rows!=volume.points.size()) throw std::invalid_argument("Invalid scalar restart.");
                for (std::size_t j=0;j<g.width;++j) {
                    auto& v=plan.initial.scalars.emplace_back();
                    for (std::size_t i=0;i<a.rows;++i) v.push_back(a.values[i*a.cols+j]);
                }
            }
        }
        const double entries=std::max<std::size_t>(1,plan.times.size())*
            (double(space.points.size())*5+double(volume.elements.size())*16+
             double(c.mesh.boundary.size())*7+double(volume.points.size())*(1+plan.scalars.size()));
        if (entries>5.e6 || entries>m.limits.maxBytes/96.) throw std::length_error("Reduce the number of saved frames or mesh size.");
        auto result=mp::solveFlowStudy(c,plan,check);
        return mpFlowRecord(record,plan,groups,kind,name,c,result,span);
    }
    Value mpFlowTable(const std::vector<double>& values,std::size_t width,SourceSpan span) {
        if (!width || values.empty() || values.size()%width) throw std::invalid_argument("Empty or incomplete flow table.");
        return numericResult(values,values.size()/width,width,1,span);
    }
    Value mpFlowPoints(std::span<const mp::Point> rows,int d,SourceSpan span) {
        std::vector<double> a;
        a.reserve(rows.size()*d);
        for (auto& x:rows) a.insert(a.end(),x.begin(),x.begin()+d);
        return mpFlowTable(a,d,span);
    }
    Value mpFlowRecord(const MpFields* st,const mp::FlowPlan& p,const std::vector<MpScalarGroup>& groups,
                       const std::string& kind,const std::string& name,const mp::Component& c,
                       const mp::FlowHistory& result,SourceSpan span) {
        const auto& first=result.frames.front().flow.space;
        const int d=c.mesh.dimension;
        auto tab=[&](const auto& v,std::size_t cols=1){return mpFlowTable(v,cols,span);};
        auto pts=[&](const auto& v){return mpFlowPoints(v,d,span);};
        std::vector<double> cells,tags;
        for (const auto& el:first.domain.elements) {
            tags.push_back(double(el.cell.tag));
            for (int j=0;j<=d;++j) cells.push_back(double(el.cell.nodes[j]+1));
        }
        const auto corners=pts(first.domain.points);
        const auto nodes=pts(first.points);
        const bool timed=!p.times.empty();
        MpFields common{{"format",std::string("MPSolution-1")},{"name",mpGet(st,"name")},{"component",c.name},
            {"fields",mpGet(st,"field")},{"location",std::string("region")},{"dimension",I(d)},
            {"geometry_order",I(c.mesh.midpoints.empty()?1:2)},{"measure",first.measure},{"regions",tab(tags)},
            {"cells",tab(cells,d+1)},{"steps",I(result.steps.size())},{"method",std::string(timed?(p.bdf2?"bdf2":"be"):"stationary")},
            {"solver",p.momentum.solver},{"coupling",std::string(p.buoyancy?(p.buoyancy->monolithic?"monolithic":"segregated"):groups.empty()?"none":"sequential")}};
        MpFields frames,main;
        for (const auto& frame:result.frames) {
            tick(span);
            const auto& f=frame.flow;
            common["time"]=frame.time;
            common["converged"]=I(!timed || !frames.empty());
            MpFields row=common,bundle;
            row["flow_kind"]=kind; row["field"]=name; row["unit"]=std::string("m/s"); row["width"]=I(d); row["order"]=I(2);
            row["dofs"]=I(d*f.velocity.size()+f.pressure.size());
            row["pressure_dofs"]=I(f.pressure.size()); row["pressure_gauges"]=I(f.pressureGauges);
            row["iterations"]=I(f.iterations); row["linear_iterations"]=I(f.linearIterations);
            row["coupled_iterations"]=I(frame.coupledIterations); row["coupled_residual"]=frame.coupledResidual;
            row["residual"]=f.residual;
            if (!f.history.empty()) row["history"]=tab(f.history);
            row["points"]=nodes; row["values"]=row["velocity"]=pts(f.velocity);
            row["pressure_points"]=corners; row["pressure"]=tab(f.pressure);
            row["viscosity"]=tab(f.viscosity); row["divergence"]=tab(f.divergence);
            row["divergence_l2"]=f.divergenceL2; row["divergence_max"]=f.divergenceMax;
            std::vector<double> speed,stress,vorticity;
            for (auto& x:f.velocity) speed.push_back(std::hypot(x[0],x[1],x[2]));
            for (auto& t:f.stress) for (int index:{0,4,8,1,5,2}) stress.push_back(t[index]);
            for (auto& v:f.vorticity) vorticity.push_back(v[2]);
            row["max_speed"]=*std::max_element(speed.begin(),speed.end());
            row["speed"]=tab(speed); row["fluid_stress"]=tab(stress,6);
            row["vorticity"]=d==2?tab(vorticity):pts(f.vorticity);
            row["flow_rate"]=tab(f.flowRate); row["force"]=pts(f.force); row["wall_shear"]=pts(f.wallShear);
            double in=0,out=0;
            for (double x:f.flowRate) {in-=std::min(0.,x); out+=std::max(0.,x);}
            row["balance"]=out-in; row["inflow"]=in; row["outflow"]=out;
            bundle[name]=makeRecord(row,span);
            for (const auto& g:groups) {
                auto data=common;
                data["field"]=g.name; data["unit"]=g.unit; data["order"]=I(1);
                data["flow_kind"]=g.kind; data["width"]=I(g.width);data["algebra"]=g.algebra;
                data["points"]=corners; data["dofs"]=I(first.domain.points.size()*g.width);
                auto columns=[&](auto member) {
                    auto count=(frame.scalars.at(g.start).*member).size();
                    std::vector<double> v;
                    for (std::size_t i=0;i<count;++i) for (std::size_t j=0;j<g.width;++j)
                        v.push_back((frame.scalars.at(g.start+j).*member).at(i));
                    return v;
                };
                data["values"]=tab(columns(&mp::TransportResult::values),g.width);
                const auto rates=columns(&mp::TransportResult::boundaryFlux);
                if (!rates.empty()) {
                    data["boundary_flux"]=tab(rates,g.width);
                    MpFields labels;
                    for (std::size_t i=0;i<g.boundaries.size();++i) labels["side"+std::to_string(i+1)]=g.boundaries[i];
                    data["boundaries"]=makeRecord(std::move(labels),span);
                }
                std::vector<double> balances;
                for (std::size_t j=0;j<g.width;++j) balances.push_back(frame.scalars.at(g.start+j).balance);
                data["balances"]=tab(balances);
                double worst=0;
                for (double value:balances) worst=std::max(worst,std::abs(value));
                data["balance"]=g.width==1?balances.front():worst;
                if (g.width==1) {
                    auto& r=frame.scalars.at(g.start);
                    data["inflow"]=r.inflow; data["outflow"]=r.outflow; data["uptake"]=r.uptake;
                    data["inventory"]=r.inventory; data["source"]=r.source; data["decay"]=r.decay; data["storage"]=r.storage;
                }
                bundle[g.name]=makeRecord(std::move(data),span);
            }
            main=std::move(row);
            main["solutions"]=makeRecord(std::move(bundle),span);
            if (timed) frames.emplace("frame"+std::to_string(frames.size()+1),main.at("solutions"));
        }
        main["support_model"]=mpGet(st,"model");
        main["study_settings"]=mpGet(st,"settings");
        main["parameter_state"]=makeRecord({},span);
        if (timed) {
            main["times"]=tab(p.times); main["flow_frames"]=makeRecord(std::move(frames),span);
            main["timesteps"]=tab(result.steps); main["step_times"]=tab(result.stepTimes);
            if (!p.events.empty()) main["event_times"]=tab(p.events);
            main["errors"]=tab(result.errors); main["rejected_steps"]=I(result.rejected);
        }
        return makeRecord(std::move(main),span);
    }
    Value mpFlowResume(const Value& prior,const MpFields* opts,SourceSpan span) {
        const auto* r=mpRecord(prior,"MPSolution-1");
        mpKeys(opts,{"times","step","max_steps","events","relative_tolerance","absolute_tolerance","end_time"});
        if (!mpIsFlow(mpOption(r,"flow_kind")) || !extraOption(r,"times"))
            throw std::invalid_argument("Resume the primary transient velocity field.");
        const auto* saved=recordFields(mpGet(r,"study_settings"));
        if (!saved) throw std::invalid_argument("Invalid flow study settings.");
        auto updates=*saved;
        updates.erase("events");
        if (auto* end=extraOption(opts,"end_time")) {
            if (extraOption(opts,"times")) throw std::invalid_argument("Use end_time or times.");
            updates["times"]=mpFlowTable({real(mpGet(r,"time"),span),real(*end,span)},1,span);
        } else updates["times"]=mpGet(opts,"times");
        for (auto& [key,value]:*opts) if (key!="end_time") updates[key]=value;
        MpFields st{{"model",mpGet(r,"support_model")},{"component",mpGet(r,"component")},{"field",mpGet(r,"fields")},
                    {"settings",makeRecord(std::move(updates),span)},{"name",mpGet(r,"name")}};
        return mpFlowSolve(&st,mpText(mpGet(r,"field")),span,r);
    }
    Value mpGetFrame(const MpFields* r,I index,SourceSpan span) {
        auto& saved=mpGet(recordFields(mpGet(r,"flow_frames")),"frame"+std::to_string(index));
        auto data=*mpRecord(mpGet(recordFields(saved),mpText(mpGet(r,"field"))),"MPSolution-1");
        data["support_model"]=mpGet(r,"support_model");
        data["solutions"]=saved;
        return makeRecord(std::move(data),span);
    }
    mp::FlowPaths mpPaths(const MpFields* r,const mp::Space& space,const Value& seeds,const MpFields* o,bool path,
                          bool plot,SourceSpan span) {
        const int d=space.domain.dimension;
        if (!mpIsFlow(mpOption(r,"flow_kind"))) throw std::invalid_argument("Use a velocity solution for paths.");
        auto t=cadTable(seeds,span);
        auto x=mpPointRows(t,d,t.rows);
        mp::TraceOptions options;
        options.maxSteps=mpInteger(o,"max_steps",200,10000,span);
        options.step=extraReal(o,plot?"streamline_step":"step",0,span);
        auto direction=mpOption(o,"direction","forward");
        if (direction!="forward" && direction!="backward") throw std::invalid_argument("Use forward or backward.");
        options.backward=direction=="backward";
        std::vector<std::vector<mp::Point>> storage;
        std::vector<mp::FlowSample> samples;
        auto sample=[&](const MpFields* row) {
            storage.push_back(mpPointRows(cadTable(mpGet(row,"values"),span),d,space.points.size()));
            samples.push_back({real(mpGet(row,"time"),span),storage.back()});
        };
        if (path) {
            auto times=mpNumbers(mpGet(r,"times"),span,120);
            if (times.size()<2) throw std::invalid_argument("Pathlines require transient flow.");
            for (std::size_t i=0;i<times.size();++i) {
                auto frame=mpGetFrame(r,I(i+1),span);
                sample(recordFields(frame));
            }
        } else sample(r);
        return mp::traceFlow(space,samples,x,options,[&]{tick(span);});
    }
    Value mpFlowOperation(const std::string& cmd,const Value& selected,const std::vector<Value>& args,
                          const MpFields* opts,SourceSpan span) {
        auto* r=mpRecord(selected,"MPSolution-1");
        bool fluid=mpIsFlow(mpOption(r,"flow_kind"));
        const auto check=[&]{tick(span);};
        if (cmd=="mpframe") return mpGetFrame(r,integer(args.at(1),span),span);
        if (cmd=="mpbalance") return mpGet(r,"balance");
        const auto comp=mpText(mpGet(r,"component"));
        auto model=mpRestore(mpRecord(mpGet(r,"support_model"),"MPModel-1"),comp,span);
        const auto& c=mpFlowComponent(model,comp);
        const int d=c.mesh.dimension;
        auto space=mpVolumeSpace(r,c,span);
        auto n=space.points.size(),ne=space.elements.size();
        if (cmd=="mpforce" || cmd=="mpflowrate" || (cmd=="mpflux" && fluid)) {
            if (!fluid) throw std::invalid_argument("Expected velocity and pressure.");
            auto side=mp::domainSupport(c,mp::Entity::Boundary,mpText(args.at(1)),check);
            bool force=cmd=="mpforce";
            auto values=cadTable(mpGet(r,force?"force":"flow_rate"),span);
            if (values.rows!=c.mesh.boundary.size() || values.cols!=std::size_t(force?d:1))
                throw std::invalid_argument("Invalid fluid boundary results.");
            std::vector<double> total(values.cols);
            for (auto& e:side.elements) for (std::size_t j=0;j<values.cols;++j)
                total[j]+=values.values.at(e.parent*values.cols+j);
            if (!force) return total[0];
            return mpFlowTable(total,d,span);
        }
        if (cmd=="mpflux") {
            auto a=cadTable(mpGet(r,"boundary_flux"),span);
            if (a.cols!=1) throw std::invalid_argument("Choose a scalar field.");
            auto* labels=recordFields(mpGet(r,"boundaries"));
            for (std::size_t i=0;i<a.rows;++i)
                if (mpText(mpGet(labels,"side"+std::to_string(i+1)))==mpText(args.at(1))) return a.values.at(i);
            throw std::invalid_argument("Choose a named transport boundary with a prescribed condition.");
        }
        if (cmd=="mpstreamline" || cmd=="mppathline") {
            mpKeys(opts,{"step","max_steps","direction"});
            auto paths=mpPaths(r,space,args.at(1),opts,cmd=="mppathline",false,span);
            std::vector<double> offsets;
            for (auto i:paths.offsets) offsets.push_back(double(i+1));
            return makeRecord({{"points",mpFlowPoints(paths.points,d,span)},{"speed",mpFlowTable(paths.speed,1,span)},
                {"times",mpFlowTable(paths.time,1,span)},{"offsets",mpFlowTable(offsets,1,span)}},span);
        }
        if (cmd!="mpplot" && cmd!="mpslice" && cmd!="mpprobe" && cmd!="mpintegrate" && cmd!="mpaverage")
            throw std::invalid_argument("Unsupported operation on a fluid field.");
        auto data=cadTable(mpGet(r,"values"),span);
        if (data.rows!=n || (fluid && data.cols!=std::size_t(d))) throw std::invalid_argument("Invalid fluid field.");
        const bool drawing=cmd=="mpplot" || cmd=="mpslice";
        if (drawing) mpKeys(opts,{"quantity","coordinate","field","vectors","plane","position","clip","max_arrows","planar",
                                   "show_mesh","seeds","streamline_step","max_steps","tube_radius","direction"});
        else mpKeys(opts,{"quantity","coordinate","field"});
        auto quantity=mpOption(opts,"quantity",fluid?(drawing?"speed":"velocity"):"values");
        auto unit=mpText(mpGet(r,"unit"));
        std::size_t column=mpInteger(opts,"coordinate",1,16,span)-1;
        mp::ViewOptions view;
        std::vector<mp::Point> arrows;
        if (auto* v=extraOption(opts,"vectors")) {
            if (!fluid || mpText(*v)!="velocity") throw std::invalid_argument("Specify velocity vectors on a flow field.");
            arrows=mpPointRows(data,d,n);
            view.maxArrows=mpInteger(opts,"max_arrows",80,1000,span);
        }
        if (!fluid) {
            if (quantity!="values" && quantity!="temperature" && quantity!="concentration")
                throw std::invalid_argument("Use values on a transported field.");
        } else if (quantity=="pressure") {
            data=cadTable(mpGet(r,"pressure"),span);
            if (data.rows!=space.domain.points.size() || data.cols!=1) throw std::invalid_argument("Invalid pressure.");
            data.values.resize(n); data.rows=n;
            for (auto& [edge,i]:space.edges) data.values.at(i)=.5*(data.values.at(space.domain.local.at(edge[0]))+
                                                                  data.values.at(space.domain.local.at(edge[1])));
            unit="Pa";
        } else if (quantity=="velocity_x" || quantity=="velocity_y" || quantity=="velocity_z")
            column=std::size_t(quantity.back()-'x');
        else if (quantity=="speed" || quantity=="velocity_magnitude") data=cadTable(mpGet(r,"speed"),span);
        else if (quantity=="vorticity" || quantity=="divergence" || quantity=="viscosity") {
            view.cellValues=true;
            data=cadTable(mpGet(r,quantity),span);
            unit=quantity=="viscosity"?"Pa s":"1/s";
            if (quantity=="vorticity" && d==3 && !extraOption(opts,"coordinate")) {
                std::vector<double> mag;
                for (auto v:mpPointRows(data,3,ne)) mag.push_back(std::hypot(v[0],v[1],v[2]));
                data={ne,1,std::move(mag)};
            }
        } else if (quantity=="wall_shear") {
            // Area-weighted mean magnitudes at boundary nodes. Interior
            // points are zero in this display extension of a surface field.
            unit="Pa";
            auto wall=mpPointRows(cadTable(mpGet(r,"wall_shear"),span),d,c.mesh.boundary.size());
            const auto side=mp::buildSpace(c,mp::domainSupport(c,mp::Entity::Boundary,"",check),2,check);
            std::vector<std::size_t> ids(side.points.size());
            for (std::size_t i=0;i<side.domain.vertices.size();++i) ids[i]=space.domain.local.at(side.domain.vertices[i]);
            for (auto& [edge,i]:side.edges) ids[i]=space.edges.at(edge);
            data={n,1,std::vector<double>(n)};
            std::vector<double> area(n);
            for (std::size_t i=0;i<side.elements.size();++i) {
                const auto& v=wall.at(side.domain.elements.at(i).parent);
                const auto& e=side.elements[i];
                for (int k=0;k<e.count;++k) {
                    auto id=ids.at(e.nodes[k]);
                    data.values.at(id)+=e.measure*std::hypot(v[0],v[1],v[2]);
                    area.at(id)+=e.measure;
                }
            }
            for (std::size_t i=0;i<n;++i) if (area[i]>0) data.values[i]/=area[i];
        } else if (quantity!="velocity" && quantity!="values") throw std::invalid_argument("Unknown fluid quantity.");
        if (column>=data.cols || data.rows!=(view.cellValues?ne:n)) throw std::invalid_argument("Invalid field coordinate.");
        if (cmd=="mpprobe") {
            auto points=cadTable(args.at(1),span);
            if (points.cols!=std::size_t(d) || points.rows>50000000/std::max(n,ne))
                throw std::invalid_argument("Use one point per row in reference metres.");
            bool all=(quantity=="velocity" || quantity=="values") && !extraOption(opts,"coordinate");
            std::vector<double> out;
            for (auto x:mpPointRows(points,d,points.rows)) {
                auto [cell,bary]=mp::locate(space,x,check);
                auto& e=space.elements.at(cell);
                auto shape=mp::evaluateSpace(e,bary);
                for (std::size_t j=0;j<data.cols;++j) if (all || j==column) {
                    double q=0;
                    if (view.cellValues) q=data.values.at(cell*data.cols+j);
                    else for (int i=0;i<e.count;++i) q+=shape.values[i]*data.values.at(e.nodes[i]*data.cols+j);
                    out.push_back(q);
                }
            }
            return mpFlowTable(out,all?data.cols:1,span);
        }
        std::vector<double> scalar(data.rows);
        for (std::size_t i=0;i<data.rows;++i) scalar[i]=data.values.at(i*data.cols+column);
        if (!drawing) {
            double total=0;
            if (view.cellValues) for (std::size_t i=0;i<ne;++i) total+=space.elements[i].measure*scalar[i];
            else total=mp::integrate(space,scalar,check);
            return cmd=="mpaverage"?total/space.measure:total;
        }
        auto clip=mpOption(opts,"clip");
        if (cmd=="mpslice" || !clip.empty()) {
            auto plane=mpOption(opts,"plane","xy");
            view.axis=plane=="xy"?2:plane=="xz"?1:plane=="yz"?0:-1;
            if (d!=3 || view.axis<0 || (cmd=="mpslice" && !clip.empty()) ||
                (cmd!="mpslice" && clip!="above" && clip!="below"))
                throw std::invalid_argument("Use a 3D section or clip above or below a coordinate plane.");
            view.position=real(mpGet(opts,"position"),span);
            view.section=clip.empty()?mp::Section::Cut:clip=="above"?mp::Section::Above:mp::Section::Below;
        } else if (extraOption(opts,"plane") || extraOption(opts,"position"))
            throw std::invalid_argument("Use mpslice or specify clip.");
        auto grid=mp::sampleField(space,scalar,view,{},arrows,check);
        if (auto* seeds=extraOption(opts,"seeds")) {
            if (view.section!=mp::Section::Full) throw std::invalid_argument("Draw complete streamlines in a separate view.");
            auto paths=mpPaths(r,space,*seeds,opts,false,true,span);
            auto radius=extraReal(opts,"tube_radius",0,span);
            if (radius && d!=3) throw std::invalid_argument("Streamtubes require 3D.");
            auto tubes=mp::flowGeometry(paths,radius,check);
            if (radius) {
                if (tubes.triangles.empty()) throw std::invalid_argument("No finite streamline to draw.");
                grid=std::move(tubes); quantity="speed"; unit="m/s";
            } else grid.lines.insert(grid.lines.end(),tubes.lines.begin(),tubes.lines.end());
        }
        const bool planar=mpFlag(opts,"planar",false,span);
        if (planar) {
            if (cmd!="mpslice") throw std::invalid_argument("Use planar only for a flow cross-section.");
            auto project=[axis=view.axis](mp::Point& x){ x={x[axis==0?1:0],x[axis==2?1:2],0}; };
            for (auto& point:grid.points) project(point);
            for (auto& line:grid.lines) for (auto& point:line) project(point);
        }
        return mpDrawField(std::move(grid),planar?2:d,quantity=="values"?mpText(mpGet(r,"field")):quantity,unit,opts,span);
    }
