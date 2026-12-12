    struct FractionalField {
        ode::fractional::Field evaluate;
        std::vector<double> initial, parameters, widths;
        std::string stateNames, key, identity, coordinateLayout;
    };

    FractionalField prepareFractionalField(const Value& callable,const Value& initial,
            const std::map<std::string,Value>* options,const std::function<void(std::size_t)>& charge,SourceSpan span) {
        using ode::fractional::MathDomain;
        FractionalField result;
        std::vector<language::OdeVariable> stateLayout;
        const auto gamma=context_.gamma();
        const auto adapt=[](auto&& callback) {
            try { callback(); }
            catch(const ode::OdeError& error) {
                if(error.recoverableMath())throw MathDomain(error.what());
                throw;
            }
        };
        if(std::holds_alternative<ModelValue>(callable)) {
            auto input=chaosOdeInput(callable,initial,options,span);
            stateLayout=input.model->states;
            auto native=chaosOdeNativeOptions(span);
            native.chargeOperations=charge;
            auto prepared=std::make_shared<ode::PreparedModel>(*input.model,native);
            result.key=prepared->key();
            result.initial=std::move(input.initial);
            result.parameters=input.parameters;
            result.evaluate=[prepared,native,gamma,params=std::move(input.parameters),adapt](double time,
                    std::span<const double> state,std::span<double> rhs,std::span<double> jac) {
                adapt([&] {
                    if(jac.empty())prepared->evaluateValues(gamma,time,state,params,rhs,native);
                    else prepared->evaluateJacobian(gamma,time,state,params,rhs,jac,native);
                });
            };
        } else {
            const auto* function=std::get_if<FunctionValue>(&callable);
            if(!function||!function->definition)fail("R2670","Use a checked native RHS callback or a typed ODE declaration.",span);
            const auto& source=*function->definition;
            const auto groups=source.result==Type::Tuple?source.results.size():std::size_t(1);
            if(!groups||source.parameters.size()<groups+1||source.parameters[0].type!=Type::Real)
                fail("R2670","A native fractional callback takes real time followed by the state and fixed parameters.",span);
            std::size_t n=0;
            for(std::size_t k=0;k<groups;++k) {
                auto state=nativeParameter(source,k+1,span);
                const auto width=language::coordinateWidth(state.type,state.schema);
                if(state.type==Type::Integer||!width||width>64-n)
                    fail("R2670","Fractional states require 1..64 continuous real coordinates in supported checked types.",span);
                n+=width;
                stateLayout.push_back(std::move(state));
            }
            DerivativeInput input;
            if(const auto* tuple=std::get_if<TupleValue>(&initial)) {
                if((*tuple)->values.size()!=groups)fail("R2670","The initial tuple must match the declared RHS state groups.",span);
                std::vector<Value> point{0.0};
                point.insert(point.end(),(*tuple)->values.begin(),(*tuple)->values.end());
                input=derivativeInput(callable,makeTuple(std::move(point),span),options,span);
            } else if(groups==1&&!(stateLayout[0].type==Type::Real&&std::holds_alternative<MatrixValue>(initial))) {
                input=derivativeInput(callable,makeTuple({0.0,initial},span),options,span);
            } else {
                if(!std::ranges::all_of(stateLayout,[](const auto& state){return state.type==Type::Real;}))
                    fail("R2670","Use a typed initial tuple for mixed or grouped fractional state values.",span);
                auto samples=numericVector(initial,span,false);
                if(samples.size()!=n)fail("R2670","The real initial vector must match the declared state groups.",span);
                samples.insert(samples.begin(),0);
                input=derivativeInput(callable,numericResult(samples,1,samples.size(),1,span),options,span);
            }
            if(input.variableCoordinates!=n+1||input.flat.size()<n+1)fail("R2670","The packed RHS state layout is incomplete.",span);
            const auto schemas=native_functions::callbackResultSchemas(*input.definition);
            auto optionsNative=derivativeNativeOptions(span);
            optionsNative.chargeOperations=charge;
            auto callback=std::make_shared<native_functions::Callback>(*input.definition,optionsNative);
            const auto& types=callback->outputTypes();
            if(callback->outputCount()!=n||types.size()!=groups||schemas.size()!=groups)
                fail("R2670","The fractional RHS must return the complete declared state in input order.",span);
            for(std::size_t k=0;k<groups;++k) {
                const auto& state=stateLayout[k];
                const auto& returned=schemas[k];
                if(types[k]!=state.type||language::coordinateWidth(state.type,state.schema)!=language::coordinateWidth(types[k],returned)||
                   (state.schema&&state.schema->shape!=(returned?returned->shape:std::vector<std::size_t>{}))||
                   (state.schema&&state.schema->algebra&&(!returned||!returned->algebra||
                    state.schema->algebra->hash()!=returned->algebra->hash())))
                    fail("R2670","The fractional RHS must preserve each state type, shape and immutable algebra.",span);
            }
            result.key=callback->key();
            result.initial.assign(input.flat.begin()+1,input.flat.begin()+1+n);
            result.parameters.assign(input.flat.begin()+1+n,input.flat.end());
            native_functions::DerivativeRequest derivative;
            derivative.requestedThreads=1;
            for(std::size_t k=0;k<n;++k)derivative.active.push_back(k+1);
            result.evaluate=[callback,gamma,derivative,point=std::move(input.flat),adapt](double time,
                    std::span<const double> state,std::span<double> rhs,std::span<double> jac) mutable {
                point[0]=time;
                std::copy(state.begin(),state.end(),point.begin()+1);
                adapt([&] {
                    if(jac.empty())callback->evaluateValues(gamma,point,rhs);
                    else {
                        const auto diff=callback->evaluate(gamma,point,derivative);
                        std::copy(diff.values.begin(),diff.values.end(),rhs.begin());
                        std::copy(diff.jacobian.begin(),diff.jacobian.end(),jac.begin());
                    }
                });
            };
        }
        auto layout=nlohmann::json::array();
        for(const auto& state:stateLayout) {
            const auto width=language::coordinateWidth(state.type,state.schema);
            if(!result.stateNames.empty())result.stateNames+=",";
            result.stateNames+=state.name;
            result.widths.push_back(static_cast<double>(width));
            nlohmann::json entry{{"name",state.name},{"width",width},{"type",static_cast<int>(state.type)}};
            if(state.schema) {
                entry["shape"]=state.schema->shape;
                if(state.schema->algebra) {
                    entry["algebra"]=state.schema->algebra->id();
                    entry["algebra_hash"]=state.schema->algebra->hash();
                    entry["basis"]=state.schema->algebra->basis();
                }
            }
            if(state.type==Type::Pentarnion)entry["basis"]={"1","i","j","k","ell"};
            if(state.type==Type::Complex)entry["basis"]={"real","imaginary"};
            layout.push_back(std::move(entry));
        }
        result.coordinateLayout=layout.dump();
        result.identity=ode::detail::sha256(nlohmann::json{{"key",result.key},{"gamma",gamma},
            {"algebra",context_.id()},{"coordinates",layout},{"parameter_values",result.parameters}}.dump());
        return result;
    }

    std::optional<Value> fractionalCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text!="fdesolve"&&expression.text!="fderesume")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        const bool resume=expression.text=="fderesume";
        const auto* options=chaosFields(arguments,2,resume?
            std::set<std::string>{"additional_steps","parameters","output_stride","output_times","checkpoint","max_native_operations"}:
            std::set<std::string>{"alpha","t0","t1","steps","method","parameters","atol","rtol","max_nonlinear","max_damping",
                "output_stride","output_times","checkpoint","refine","refinement_tolerance","metric","max_native_operations"},span);
        if(!options||!(resume?options->contains("additional_steps"):
            options->contains("alpha")&&options->contains("t1")&&options->contains("steps")))
            fail("R2670",resume?"Supply additional_steps to fderesume.":"Supply alpha, t1 and steps to fdesolve.",span);

        using namespace ode::fractional;
        try {
            constexpr std::string_view checkpointFormat="PentarnionCaputo64-v1";
            Settings settings;
            History prior;
            std::size_t finalIndex=0,firstIndex=0;
            std::optional<double> upperEndpoint, endpointOutputLabel;
            Value initial=arguments[1];
            std::map<std::string,Value> bindings=*options,packed;
            std::string expectedIdentity,alphaSource,method;
            const auto canonicalHash=[&](const auto& fields) {
                return ode::detail::sha256(encodeWorkspaceValue(makeRecord(fields,span),span).dump());
            };
            if(resume) {
                const auto* fields=recordFields(arguments[1]);
                if(!fields||chaosText(fields,"format","",span)!=checkpointFormat||fields->size()!=17)
                    fail("R2670","A complete versioned binary64 Caputo checkpoint is required.",span);
                packed=*fields;
                const auto checksum=chaosText(fields,"checksum","",span);
                packed.erase("checksum");
                if(checksum!=canonicalHash(packed))fail("R2670","The fractional checkpoint data or settings have changed.",span);
                for(const auto* name:{"format","operator","model_identity","alpha_source","initial_argument","initial","values",
                                      "rhs_values","t0","h","method","atol","rtol","max_nonlinear","max_damping","bindings"})
                    if(!packed.contains(name))fail("R2670","A required fractional checkpoint field is absent.",span);
                if(chaosText(&packed,"operator","",span)!="caputo")fail("R2670","Unexpected fractional checkpoint operator.",span);
                expectedIdentity=chaosText(&packed,"model_identity","",span);
                settings.lower=real(packed.at("t0"),span);
                settings.step=real(packed.at("h"),span);
                alphaSource=std::get<std::string>(packed.at("alpha_source"));
                settings.alpha=parseOrder(alphaSource);
                method=chaosText(&packed,"method","",span);
                settings.atol=real(packed.at("atol"),span);
                settings.rtol=real(packed.at("rtol"),span);
                settings.maxNonlinear=static_cast<std::size_t>(integer(packed.at("max_nonlinear"),span));
                settings.maxDamping=static_cast<std::size_t>(integer(packed.at("max_damping"),span));
                initial=packed.at("initial_argument");
                prior.initial=numericVector(packed.at("initial"),span,false);
                const auto stored=numericArray(packed.at("values"),span),rhs=numericArray(packed.at("rhs_values"),span);
                if(stored.columns!=prior.initial.size()||stored.components!=1||rhs.components!=1||
                   stored.rows<1||rhs.rows!=stored.rows||rhs.columns!=stored.columns||stored.rows>100001)
                    fail("R2670","Incompatible fractional checkpoint history shape.",span);
                prior.values=stored.values;
                prior.rhs=rhs.values;
                firstIndex=stored.rows-1;
                finalIndex=firstIndex+static_cast<std::size_t>(chaosInteger(options,"additional_steps",0,1,100000,span));
                const auto* savedBindings=recordFields(packed.at("bindings"));
                if(!savedBindings)fail("R2670","Fractional checkpoint bindings require a record.",span);
                if(!bindings.contains("parameters")&&savedBindings->contains("parameters"))
                    bindings.emplace("parameters",savedBindings->at("parameters"));
                if(savedBindings->contains("metric"))
                    settings.metric=numericArray(savedBindings->at("metric"),span).values;
            } else {
                const auto& order=options->at("alpha");
                if(const auto* text=std::get_if<std::string>(&order))alphaSource=*text;
                else {
                    const auto& optionSource=fractionalUngroup(*expression.children.back());
                    if(optionSource.text=="options")
                        for(std::size_t i=0;i<optionSource.argumentNames.size()&&i<optionSource.children.size();++i)
                            if(optionSource.argumentNames[i]=="alpha")
                                if(auto text=fractionalLiteral(*optionSource.children[i]))alphaSource=std::move(*text);
                    if(alphaSource.empty())alphaSource=nlohmann::json(finite(real(order,span),span)).dump();
                }
                settings.alpha=parseOrder(alphaSource);
                settings.lower=chaosNumber(options,"t0",0,span);
                finalIndex=static_cast<std::size_t>(chaosInteger(options,"steps",0,1,100000,span));
                upperEndpoint=real(options->at("t1"),span);
                settings.step=uniformStep(settings.lower,*upperEndpoint,finalIndex);
                settings.atol=chaosNumber(options,"atol",settings.atol,span);
                settings.rtol=chaosNumber(options,"rtol",settings.rtol,span);
                settings.maxNonlinear=static_cast<std::size_t>(chaosInteger(options,"max_nonlinear",20,1,500,span));
                settings.maxDamping=static_cast<std::size_t>(chaosInteger(options,"max_damping",16,1,40,span));
                method=chaosText(options,"method","pece",span);
                if(const auto* metric=chaosOption(options,"metric")) {
                    const auto matrix=numericArray(*metric,span);
                    if(matrix.components!=1||matrix.logical||matrix.rows!=matrix.columns)
                        fail("R2670","Use a square real positive-definite Gram metric.",span);
                    settings.metric=matrix.values;
                }
            }
            if(method=="pece")settings.method=Method::Pece;
            else if(method=="pi_trapezoid")settings.method=Method::Implicit;
            else fail("R2670","Fractional methods are pece and pi_trapezoid.",span);
            const auto limit=static_cast<I>(std::min<std::uint64_t>(options_.maxNativeOperations,40'000'000));
            if(limit<1)fail("R1005","No native work is available for fractional integration.",span);
            settings.maxWork=static_cast<std::size_t>(chaosInteger(options,"max_native_operations",limit,1,limit,span));
            settings.maxHistoryCoordinates=std::min<std::size_t>(settings.maxHistoryCoordinates,options_.maxRetainedSolutionCoordinates);
            settings.cancelled=[this]{return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
            std::size_t charged=0;
            settings.charge=[&](std::size_t amount) {
                if(amount>settings.maxWork-charged)fail("R1005","Fractional callbacks and integration exceeded the combined work allowance.",span);
                chargeNumericWork(amount,span);
                charged+=amount;
            };
            const auto orderRefine=static_cast<unsigned>(chaosInteger(options,"refine",0,0,2,span));
            if(orderRefine&&finalIndex>(100000u>>orderRefine))fail("R2670","Refinement would exceed the supported integration grid.",span);
            const auto stride=static_cast<std::size_t>(chaosInteger(options,"output_stride",1,1,100000,span));
            const auto checkpoint=chaosInteger(options,"checkpoint",0,0,1,span)!=0;
            const auto threshold=chaosNumber(options,"refinement_tolerance",1,span);
            if(threshold<=0)fail("R2670","The scaled refinement tolerance must be positive.",span);
            std::vector<double> outputTimes;
            if(const auto* option=chaosOption(options,"output_times")) {
                if(options->contains("output_stride"))fail("R2670","Use either output_times or output_stride.",span);
                outputTimes=numericVector(*option,span,false);
                const auto last=node(settings.lower,settings.step,finalIndex);
                const auto first=node(settings.lower,settings.step,firstIndex);
                // A rounded h can put the computed final node on either side
                // of the user's endpoint. An exact t1 request denotes that node.
                if(upperEndpoint&&outputTimes.back()==*upperEndpoint) {
                    endpointOutputLabel=outputTimes.back();
                    outputTimes.back()=last;
                }
                if(!std::ranges::is_sorted(outputTimes)||std::adjacent_find(outputTimes.begin(),outputTimes.end())!=outputTimes.end()||
                    outputTimes.front()<first||outputTimes.back()>last)
                    fail("R2670","Output times must be increasing and inside the requested integration interval.",span);
            }
            auto field=prepareFractionalField(arguments[0],initial,&bindings,settings.charge,span);
            if(resume&&field.identity!=expectedIdentity)
                fail("R2670","Resume needs the same model, algebra, basis, gamma and bound parameters.",span);
            const auto n=field.initial.size();
            auto solution=solve(settings,field.evaluate,field.initial,finalIndex,std::move(prior));
            const auto rows=solution.history.rows();
            const auto accepted=rows?rows-1:0;
            const auto last=node(settings.lower,settings.step,accepted);
            auto retained=outputTimes;
            if(solution.status!="completed")retained.erase(std::upper_bound(retained.begin(),retained.end(),last),retained.end());
            auto sampled=(!outputTimes.empty()&&retained.empty())?ode::fractional::Sample{}:
                sample(settings,solution.history,retained,stride,firstIndex);
            if(endpointOutputLabel&&!sampled.times.empty()&&sampled.times.back()==outputTimes.back())
                sampled.times.back()=*endpointOutputLabel;
            std::vector<double> grids,discrepancies,scaled;
            if(orderRefine&&solution.status=="completed") {
                grids.push_back(static_cast<double>(finalIndex));
                std::optional<Result> intermediate;
                for(unsigned k=1;k<=orderRefine;++k) {
                    auto finer=settings;
                    const auto multiplier=std::size_t(1)<<k;
                    finer.step=std::ldexp(settings.step,-static_cast<int>(k));
                    auto refined=solve(finer,field.evaluate,field.initial,finalIndex*multiplier);
                    if(refined.status!="completed")break;
                    const auto& coarse=intermediate?intermediate->history:solution.history;
                    const auto change=compare(settings,coarse,refined.history,2);
                    grids.push_back(static_cast<double>(finalIndex*multiplier));
                    discrepancies.insert(discrepancies.end(),change.maximumByCoordinate.begin(),change.maximumByCoordinate.end());
                    scaled.push_back(change.maximumScaled);
                    intermediate=std::move(refined);
                }
            }
            const auto matrix=[&](const std::vector<double>& data,std::size_t r,std::size_t c) {
                return numericResult(data,r,c,1,span);
            };
            Value saved=makeRecord({},span);
            if(checkpoint&&rows) {
                if(rows>options_.maxMatrixElements/n||rows>options_.maxMatrixCoordinates/n)
                    fail("R1902","The requested complete checkpoint exceeds the matrix allocation limit.",span);
                packed={{"format",std::string(checkpointFormat)},{"operator",std::string("caputo")},
                    {"model_identity",field.identity},{"alpha_source",alphaSource},{"method",method},
                    {"t0",settings.lower},{"h",settings.step},{"atol",settings.atol},{"rtol",settings.rtol},
                    {"max_nonlinear",I(settings.maxNonlinear)},{"max_damping",I(settings.maxDamping)},
                    {"initial_argument",initial},{"initial",matrix(field.initial,1,n)},
                    {"values",matrix(solution.history.values,rows,n)},{"rhs_values",matrix(solution.history.rhs,rows,n)},
                    {"bindings",makeRecord({},span)}};
                // Group optional, checkpoint-compatible inputs in one stable nested field.
                std::map<std::string,Value> extras;
                if(const auto* params=chaosOption(&bindings,"parameters"))extras.emplace("parameters",*params);
                if(!settings.metric.empty())extras.emplace("metric",matrix(settings.metric,n,n));
                packed["bindings"]=makeRecord(std::move(extras),span);
                packed.emplace("checksum",canonicalHash(packed));
                saved=makeRecord(std::move(packed),span);
            }
            const auto completed=solution.status=="completed";
            const auto actual=settings.alpha==1?"boost_odeint_rk4":method;
            const auto sampleRows=sampled.times.size();
            return makeRecord({{"t",matrix(sampled.times,sampleRows,1)},{"values",matrix(sampled.values,sampleRows,n)},
                {"rhs_values",matrix(sampled.rhs,sampleRows,n)},{"state_names",field.stateNames},
                {"state_widths",matrix(field.widths,1,field.widths.size())},{"coordinate_layout",field.coordinateLayout},
                {"parameter_coordinates",matrix(field.parameters,1,field.parameters.size())},{"model_identity",field.identity},
                {"operator",std::string("caputo")},{"alpha",settings.alpha},{"alpha_source",alphaSource},
                {"lower_terminal",settings.lower},{"h",settings.step},{"last_time",last},
                {"dimension",I(n)},{"requested_steps",I(finalIndex)},{"accepted_steps",I(accepted)},
                {"completed",I(completed)},{"status",solution.status},{"evidence",std::string("numerical")},
                {"method",method},{"actual_method",std::string(actual)},{"backend",std::string("binary64")},
                {"interpolation",std::string(sampled.interpolated?"piecewise_linear":"grid_samples")},
                {"jacobian",std::string(settings.alpha<1&&settings.method==Method::Implicit?"native_automatic":"not_used")},
                {"rhs_evaluations",I(solution.rhsCalls)},{"jacobian_evaluations",I(solution.jacobianCalls)},
                {"nonlinear_iterations",I(solution.nonlinear)},{"rejected_trials",I(solution.rejectedTrials)},
                {"scaled_residual",solution.residual},{"scaled_correction",solution.correction},
                {"history_operations",I(solution.historyWork)},{"native_operations",I(charged)},
                {"history_coordinates",I(solution.history.rhs.size()+solution.history.values.size())},
                {"refinement_grids",matrix(grids,grids.size(),1)},
                {"refinement_discrepancies",matrix(discrepancies,scaled.size(),n)},
                {"refinement_scaled",matrix(scaled,scaled.size(),1)},
                {"refinement_completed",I(orderRefine&&scaled.size()==orderRefine)},
                {"refinement_met",I(orderRefine&&scaled.size()==orderRefine&&scaled.back()<=threshold)},
                {"output_times_truncated",I(outputTimes.size()!=retained.size())},
                {"checkpoint",saved},{"checkpoint_available",I(checkpoint&&rows)}},span);
        } catch(const Error& error) {
            fail(error.kind==ErrorKind::Cancelled?"R1006":error.kind==ErrorKind::Resource?"R1005":"R2670",error.what(),span);
        } catch(const ode::OdeError& error) {
            fail(error.code,error.what(),error.span.length?error.span:span);
        }
    }
