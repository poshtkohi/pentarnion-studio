    std::optional<Value> itoSystemCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text!="sdesolve_ito_system")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        const auto* fields=chaosFields(arguments,3,{"duration","fine_steps","paths","seed","first_path",
            "method","interpretation","parameters","event_normals","event_levels","max_native_operations"},span);
        if(!fields||!fields->contains("duration")||!fields->contains("fine_steps")||
           !fields->contains("paths")||!fields->contains("seed"))
            fail("R2664","Stochastic system refinement needs duration, fine_steps, paths and seed.",span);

        const bool compiled=std::holds_alternative<FunctionValue>(arguments[0]);
        Type kind=Type::Real;
        UniversalDefinition definition;
        std::vector<double> initial;
        if(const auto* value=std::get_if<P>(&arguments[2])) {
            if(value->context().gamma()!=context_.gamma())
                fail("R2664","The initial Pentarnion uses a different active algebra parameter.",span);
            kind=Type::Pentarnion;
            initial.assign(value->coefficients().begin(),value->coefficients().end());
        } else if(const auto* value=std::get_if<UniversalElement>(&arguments[2])) {
            kind=Type::Element;
            definition=value->definition();
            initial.assign(value->coefficients().begin(),value->coefficients().end());
        } else if(const auto* value=std::get_if<std::complex<double>>(&arguments[2])) {
            kind=Type::Complex;
            initial={value->real(),value->imag()};
        } else initial=numericVector(arguments[2],span,false);
        const auto n=initial.size();
        if(n<1||n>ode::ito::system_detail::maxDimension)
            fail("R2664","Use 1 to 32 real state coordinates.",span);
        if(!compiled&&(kind!=Type::Real||fields->contains("parameters")))
            fail("R2664","Constant matrices use a real initial vector without callback parameters.",span);

        const auto limit=static_cast<I>(std::min<std::uint64_t>(options_.maxNativeOperations,24'000'000));
        if(limit<1)fail("R1005","No native work is available for stochastic simulation.",span);
        const auto method=chaosText(fields,"method","euler",span);
        if(method!="euler"&&method!="milstein"&&method!="milstein_commutative")
            fail("R2664","Select euler, milstein for one driver, or milstein_commutative.",span);

        ode::ito::SystemRequest request;
        request.initial=initial;
        request.duration=real(fields->at("duration"),span);
        request.fineSteps=static_cast<std::size_t>(chaosInteger(fields,"fine_steps",0,4,250000,span));
        request.paths=static_cast<std::size_t>(chaosInteger(fields,"paths",0,1,100000,span));
        request.seed=static_cast<std::uint64_t>(chaosInteger(fields,"seed",0,0,std::numeric_limits<I>::max(),span));
        request.firstPath=static_cast<std::size_t>(chaosInteger(fields,"first_path",1,1,1'000'000'000,span));
        request.milstein=method!="euler";
        const auto interpretation=chaosText(fields,"interpretation","ito",span);
        if(interpretation!="ito"&&interpretation!="stratonovich")
            fail("R2664","Use interpretation ito or stratonovich.",span);
        request.stratonovich=interpretation=="stratonovich";
        request.maximumWork=static_cast<std::size_t>(chaosInteger(fields,"max_native_operations",limit,1,limit,span));
        request.cancelled=[this]{return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        std::size_t charged=0;
        const auto charge=[&](std::size_t units) {
            if(units>request.maximumWork-charged)
                fail("R1005","Stochastic system fields and integration exceeded the combined work allowance.",span);
            chargeNumericWork(units,span);
            charged+=units;
        };
        request.charge=charge;

        auto constDrift=std::vector<double>{};
        NumericArray constNoise,eventNormals;
        std::vector<double> eventLevels;
        const auto* normals=chaosOption(fields,"event_normals");
        const auto* levels=chaosOption(fields,"event_levels");
        if(bool(normals)!=bool(levels))fail("R2664","Supply event_normals and event_levels together.",span);
        if(normals) {
            eventNormals=numericArray(*normals,span);
            eventLevels=numericVector(*levels,span,false);
            if(eventNormals.components!=1||eventNormals.logical||eventNormals.columns!=n||
               eventNormals.rows!=eventLevels.size()||eventLevels.size()>ode::ito::system_detail::maxEvents)
                fail("R2664","Use up to eight event normals with one real component per state coordinate.",span);
            request.eventNormals=eventNormals.values;
            request.eventLevels=eventLevels;
        }

        struct Field {
            native_functions::Callback callback;
            std::vector<double> point;
        };
        std::vector<Field> callbacks;
        native_functions::DerivativeRequest derivative;
        derivative.requestedThreads=1;
        for(std::size_t k=0;k<n;++k)derivative.active.push_back(k+1);
        if(compiled) {
            std::vector<Value> noise;
            if(const auto* tuple=std::get_if<TupleValue>(&arguments[1]))noise=(*tuple)->values;
            else noise.push_back(arguments[1]);
            request.drivers=noise.size();
            if(!request.drivers||request.drivers>ode::ito::system_detail::maxDrivers)
                fail("R2664","Supply one to eight native diffusion callbacks.",span);
            if(request.drivers>1&&method=="milstein")
                fail("R2664","Multiple diffusion fields need Euler or an explicit milstein_commutative assumption.",span);
            auto native=derivativeNativeOptions(span);
            native.chargeOperations=charge;
            std::map<std::string,Value> bindings;
            if(const auto* parameters=chaosOption(fields,"parameters"))bindings.emplace("parameters",*parameters);
            const auto dummy=numericResult(std::vector<double>(n+1),1,n+1,1,span);
            const auto groups=kind==Type::Real?n:std::size_t(1);
            const auto sameBasis=[&](const auto& schema) {
                return kind!=Type::Element||(schema&&schema->algebra&&schema->algebra->hash()==definition->hash());
            };
            const auto prepare=[&](const Value& callable) {
                const auto* handle=std::get_if<FunctionValue>(&callable);
                if(!handle||!handle->definition||handle->definition->parameters.size()<groups+1||
                   handle->definition->parameters.front().type!=Type::Real)
                    fail("R2664","Each Itô field takes a leading real time followed by the complete typed state.",span);
                for(std::size_t k=0;k<groups;++k) {
                    const auto parameter=nativeParameter(*handle->definition,k+1,span);
                    if(parameter.type!=kind||!sameBasis(parameter.schema))
                        fail("R2664","Itô callbacks must preserve all state types and immutable algebras.",span);
                }
                auto input=derivativeInput(callable,dummy,&bindings,span);
                const auto schemas=native_functions::callbackResultSchemas(*input.definition);
                native_functions::Callback callback(*input.definition,native);
                if(callback.outputCount()!=n||callback.outputTypes().size()!=groups||schemas.size()!=groups||
                   !std::ranges::all_of(callback.outputTypes(),[&](Type type){return type==kind;})||
                   !std::ranges::all_of(schemas,sameBasis))
                    fail("R2664","Each Itô field must return the complete typed state in input order.",span);
                callbacks.push_back({std::move(callback),std::move(input.flat)});
            };
            prepare(arguments[0]);
            for(const auto& item:noise)prepare(item);
            request.field=[&](std::size_t index,double time,std::span<const double> state,
                             std::span<double> value,std::span<double> jacobian) {
                auto& field=callbacks[index];
                field.point[0]=time;
                std::copy(state.begin(),state.end(),field.point.begin()+1);
                if(jacobian.empty())field.callback.evaluateValues(context_.gamma(),field.point,value);
                else {
                    const auto result=field.callback.evaluate(context_.gamma(),field.point,derivative);
                    std::copy(result.values.begin(),result.values.end(),value.begin());
                    std::copy(result.jacobian.begin(),result.jacobian.end(),jacobian.begin());
                }
            };
        } else {
            constDrift=numericVector(arguments[0],span,false);
            constNoise=numericArray(arguments[1],span);
            if(constDrift.size()!=n||constNoise.components!=1||constNoise.logical||constNoise.rows!=n)
                fail("R2664","Constant drift and diffusion rows must match the real state dimension.",span);
            request.drivers=constNoise.columns;
            request.constantDrift=constDrift;
            request.constantDiffusion=constNoise.values;
        }

        const auto eventCount=eventLevels.size();
        const auto width=std::max({std::size_t(1),n,request.drivers,2*eventCount});
        if(request.paths>options_.maxMatrixElements/width||request.paths>options_.maxMatrixCoordinates/width)
            fail("R1902","Stochastic system samples exceed the array allocation limit.",span);
        try {
            const auto answer=ode::ito::refineSystem(request);
            const auto matrix=[&](const auto& values,std::size_t rows,std::size_t columns) {
                return numericResult(values,rows,columns,1,span);
            };
            std::map<std::string,Value> report{
                {"terminal_coarse",matrix(answer.terminal[0],request.paths,n)},
                {"terminal_middle",matrix(answer.terminal[1],request.paths,n)},
                {"terminal_fine",matrix(answer.terminal[2],request.paths,n)},
                {"brownian_terminal",matrix(answer.brownian,request.paths,request.drivers)},
                {"mean",matrix(answer.mean,3,n)},{"fine_covariance",matrix(answer.covariance,n,n)},
                {"paired_rms",matrix(answer.pairedRms,2,n)},{"paired_bias",matrix(answer.pairedBias,2,n)},
                {"paired_standard_error",matrix(answer.pairedStandardError,2,n)},
                {"paired_norm",matrix(std::vector<double>(answer.pairedNorm.begin(),answer.pairedNorm.end()),2,1)},
                {"event_summary",matrix(answer.eventSummary,eventCount,7)},
                {"event_brackets",matrix(answer.eventBrackets,request.paths,2*eventCount)},
                {"bridge_summary",matrix(answer.bridgeSummary,compiled?0:eventCount,2)},
                {"grid_steps",matrix(std::vector<double>{double(request.fineSteps/4),double(request.fineSteps/2),
                    double(request.fineSteps)},3,1)},
                {"coordinates",I(n)},{"drivers",I(request.drivers)},{"paths",I(request.paths)},
                {"native_operations",I(charged)},{"seed",I(request.seed)},{"first_path",I(request.firstPath)},
                {"sample_variance_available",I(request.paths>1)},{"duration",request.duration},
                {"paired_order_available",I(answer.orderAvailable)},{"paired_order",answer.pairedOrder},
                {"method",method},{"interpretation",interpretation},{"event_evidence",std::string(eventCount?
                    (compiled?"sampled_grid_hits":"sampled_grid_hits_and_exact_constant_bridge_law"):"not_requested")},
                {"state_kind",std::string(kind==Type::Element?"declared_algebra":
                    kind==Type::Pentarnion?"pentarnion":kind==Type::Complex?"complex":"real")}
            };
            if(kind==Type::Pentarnion)
                report.emplace("terminal_algebra",numericResult(answer.terminal[2],request.paths,1,5,span));
            else if(kind==Type::Element) {
                auto typed=newUniversalMatrix(definition,request.paths,1,span);
                typed->values=answer.terminal[2];
                report.emplace("terminal_algebra",UniversalMatrix(std::move(typed)));
            }
            return makeRecord(std::move(report),span);
        } catch(const ode::ito::Error& error) {
            using Kind=ode::ito::ErrorKind;
            fail(error.kind==Kind::Resource?"R1005":error.kind==Kind::Cancelled?"R1006":
                 error.kind==Kind::Arithmetic?"R2665":"R2664",error.what(),span);
        }
    }
