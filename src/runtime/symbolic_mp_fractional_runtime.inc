    SymbolicData mpFractionalRuntimeVector(const Value& input,SourceSpan span,WorkflowPrecision& policy) {
        const auto* tensor=std::get_if<TensorValue>(&input);
        if(!tensor) {
            auto data=workflowLiftValue(input,span);
            workflowInheritPrecision(policy,data);
            return data;
        }
        if((*tensor)->shape.size()!=1||!language::precisionScalarType((*tensor)->entryType)||
           language::complexPrecisionType((*tensor)->entryType))
            fail("R2560","Use a rank-one real precision tensor for MPFR Caputo inputs.",span);
        SymbolicData data;
        data.type=Type::SymbolicMatrix;
        data.rows=(*tensor)->shape[0];
        for(const auto& cell:(*tensor)->precisionValues) {
            tick(span);
            workflowMerge(data,*cell);
            workflowInheritPrecision(policy,*cell);
            data.entries.push_back(cell->entries.front());
        }
        return data;
    }

    Value workflowMultiprecisionFractional(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto& arguments=expression.children;
        const bool resume=expression.text=="mpfderesume";
        const bool descriptor=arguments.front()->type==Type::Record;
        // A checked fractional descriptor is a distinct kind of record.
        SymbolicData model;
        std::string originalIdentity;
        SymbolicJson typedStates=SymbolicJson::array(),typedParameters=SymbolicJson::array();
        std::optional<Value> descriptorValue;
        if(descriptor) {
            descriptorValue=evaluate(*arguments[0],depth+1);
            model=fractionalModelData(*descriptorValue,span);
            typedStates=model.metadata.value("state_descriptors",SymbolicJson::array());
            typedParameters=model.metadata.value("parameter_descriptors",SymbolicJson::array());
            if(!typedStates.empty())
                originalIdentity=ode::detail::sha256(model.metadata.value("original_source",std::string{}));
        } else if(arguments[0]->type==Type::OdeModel) {
            const auto source=evaluate(*arguments[0],depth+1);
            if(const auto* checked=std::get_if<ModelValue>(&source);checked&&checked->definition) {
                const auto& definition=*checked->definition;
                const auto describe=[&](const language::OdeVariable& variable) {
                    SymbolicJson layout={{"name",variable.name},{"type",language::typeName(variable.type)},
                        {"width",language::coordinateWidth(variable.type,variable.schema)}};
                    if(variable.type==Type::Element&&variable.schema&&variable.schema->algebra) {
                        layout["algebra_hash"]=variable.schema->algebra->hash();
                        layout["basis"]=variable.schema->algebra->basis();
                    } else if(variable.type==Type::Pentarnion) {
                        layout["algebra_id"]="A_gamma_v1";
                        layout["gamma"]=workflowGamma();
                        layout["basis"]={"1","i","j","k","ell"};
                    }
                    return layout;
                };
                for(const auto& state:definition.states)typedStates.push_back(describe(state));
                for(const auto& parameter:definition.parameters)typedParameters.push_back(describe(parameter));
                if(definition.origin&&definition.origin->source&&
                   definition.span.offset<=definition.origin->source->size()&&
                   definition.span.length<=definition.origin->source->size()-definition.span.offset)
                    originalIdentity=ode::detail::sha256(definition.origin->source->substr(
                        definition.span.offset,definition.span.length));
            }
            auto call=expression;
            call.children={arguments[0]};
            model=workflowModel(call,depth);
        } else model=workflowLift(*arguments[0],depth+1);
        if(model.type!=Type::SymbolicModel||model.complex)
            fail("R2560","MPFR Caputo integration needs a checked real-coordinate model. Use explicit real/imaginary coordinates for a complex model.",span);
        const auto dimensions=model.metadata.at("states").get<std::vector<std::string>>();
        if(dimensions.empty()||dimensions.size()>16||dimensions.size()!=model.entries.size())
            fail("R2560","MPFR Caputo integration permits one to sixteen lowered real coordinates.",span);
        const auto clock=model.metadata.at("time").get<std::string>();
        const auto declared=model.metadata.value("parameters",std::vector<std::string>{});
        std::map<std::string,std::string> rename{{clock,"mpfde_clock"}};
        std::map<std::string,std::string> parameters;
        std::vector<std::string> coordinateNames,canonicalStates;
        for(std::size_t k=0;k<dimensions.size();++k) {
            const auto id="mpfde_state_"+std::to_string(k+1);
            rename.emplace(dimensions[k],id);
            canonicalStates.push_back(id);
            coordinateNames.push_back(symbolicReplaceNames(dimensions[k],model.names));
        }
        // Typed lowering allocates private names afresh each time. Rebind them in
        // structural order before comparing a checkpoint in a second session.
        for(const auto& id:declared) {
            const auto label=symbolicReplaceNames(id,model.names);
            if(rename.contains(id)||parameters.contains(label))
                fail("R2560","The MPFR Caputo parameter layout is ambiguous.",span);
            const auto canonical="mpfde_param_"+std::to_string(parameters.size()+1);
            rename.emplace(id,canonical);
            parameters.emplace(label,canonical);
        }
        std::map<std::string,std::string> implicitParameters;
        if(declared.empty())
            for(const auto& [id,label]:model.names)if(!rename.contains(id)) {
                if(!implicitParameters.emplace(label,id).second)
                    fail("R2560","The MPFR Caputo parameter name is ambiguous: "+label,span);
            }
        for(const auto& [label,id]:implicitParameters) {
            const auto canonical="mpfde_param_"+std::to_string(parameters.size()+1);
            parameters.emplace(label,canonical);
            rename.emplace(id,canonical);
        }
        auto canonicalEquations=SymbolicJson::array();
        for(const auto& equation:model.entries)canonicalEquations.push_back(symbolicReplaceNames(equation,rename));
        auto canonicalGuards=SymbolicJson::array();
        for(const auto& guard:model.conditions)
            canonicalGuards.push_back({{"relation",guard.at("relation")},
                {"expression",symbolicReplaceNames(guard.at("expression").get<std::string>(),rename)}});
        auto identity=SymbolicJson{{"schema",1},{"states",coordinateNames},{"parameters",parameters},
            {"equations",canonicalEquations},{"guards",canonicalGuards},{"gamma",workflowGamma()},
            {"basis",model.algebra?model.algebra->hash():std::string{}},{"model_gamma",model.gamma},
            {"clock",symbolicReplaceNames(clock,model.names)},{"input_approximate",model.approximate},
            {"checked_source",originalIdentity}};
        if(!typedStates.empty()) {
            identity["typed_states"]=typedStates;
            identity["typed_parameters"]=typedParameters;
        }
        if(descriptor) {
            for(const auto* key:{"alpha","lower_terminal","initial_coordinates"})
                identity[key]=model.metadata.at(key);
        }
        const auto modelIdentity=ode::detail::sha256(identity.dump());
        SymbolicJson request{{"action","mp_fractional_ivp"},{"abi","penta_mp_caputo_v1"},{"domain","real"},
            {"entries",std::move(canonicalEquations)},{"states",std::move(canonicalStates)},
            {"time","mpfde_clock"},{"conditions",std::move(canonicalGuards)},{"approximate",model.approximate},
            {"parameters",SymbolicJson::object()}};
        WorkflowPrecision precision;
        const auto liftedScalar=[&](const Value& value,const std::string& name) {
            if(const auto* source=std::get_if<std::string>(&value))return *source;
            const auto lowered=workflowLiftValue(value,span);
            if(lowered.complex||lowered.entries.size()!=1||!(lowered.type==Type::Symbolic||
                language::precisionScalarType(lowered.type)))
                fail("R2560","The MPFR Caputo "+name+" option requires a closed real scalar or exact source text.",span);
            request["approximate"]=request.at("approximate").get<bool>()||lowered.approximate;
            workflowInheritPrecision(precision,lowered);
            return lowered.entries.front();
        };
        const auto readOptions=[&](const Value& options) {
            const auto* fields=recordFields(options);
            if(!fields)fail("R2560","MPFR Caputo settings need an options record.",span);
            return fields;
        };
        const auto settings=evaluate(*arguments.back(),depth+1);
        const auto* fields=readOptions(settings);
        SymbolicJson suppliedParameters=SymbolicJson::object();
        if(const auto input=fields->find("parameters");input!=fields->end()) {
            for(const auto& [label,binding]:*readOptions(input->second)) {
                if(!parameters.contains(label))fail("R2560","Unrecognized MPFR Caputo parameter: "+label,span);
                suppliedParameters[parameters.at(label)]=liftedScalar(binding,label);
            }
        }

        I work=8000000;
        I digits=0;
        if(resume) {
            const auto stored=evaluate(*arguments[1],depth+1);
            const auto* checkpoint=recordFields(stored);
            const auto stringField=[&](const char* key) -> const std::string& {
                if(!checkpoint||!checkpoint->contains(key)||
                   !std::holds_alternative<std::string>(checkpoint->at(key)))
                    fail("R2560","A valid MPFR Caputo checkpoint is required.",span);
                return std::get<std::string>(checkpoint->at(key));
            };
            if(stringField("format")!="PentarnionMPFRCaputoCheckpoint-v1")
                fail("R2560","Unrecognized MPFR Caputo checkpoint version.",span);
            const auto& exactHistory=stringField("payload");
            if(exactHistory.size()>1950000||ode::detail::sha256(exactHistory)!=stringField("sha256"))
                fail("R2560","The MPFR Caputo checkpoint exceeds its limit or has a damaged history.",span);
            auto data=SymbolicJson::parse(exactHistory,nullptr,false);
            if(!data.is_object()||data.value("model_identity",std::string{})!=modelIdentity)
                fail("R2560","The MPFR Caputo checkpoint model, algebra, order or lower terminal is incompatible.",span);
            if(fields->contains("parameters")&&suppliedParameters!=data.at("parameters"))
                fail("R2560","The MPFR Caputo checkpoint parameter bindings differ.",span);
            for(const auto* key:{"initial","alpha","t0","digits","method","parameters","history",
                                "max_newton","max_halvings","atol","rtol"})
                if(data.contains(key))request[key]=std::move(data.at(key));
            request["approximate"]=data.value("approximate",false)||request.at("approximate").get<bool>();
            request["retain_checkpoint"]=true;
            request["output_times"]=SymbolicJson::array();
            digits=request.at("digits").get<I>();
        } else {
            auto samples=mpOdeCoordinates(*arguments[descriptor?1:2],depth+1,precision);
            if(samples.complex||samples.entries.empty()||(samples.rows>1&&samples.columns>1))
                fail("R2560","MPFR Caputo output times require a nonempty real vector.",span);
            request["output_times"]=samples.entries;
            request["approximate"]=samples.approximate||request.at("approximate").get<bool>();
            if(descriptor) {
                const auto& initialValue=recordFields(*descriptorValue)->at("initial");
                if(const auto* scalar=std::get_if<SymbolicValue>(&initialValue))
                    workflowInheritPrecision(precision,**scalar);
                else if(const auto* tensor=std::get_if<TensorValue>(&initialValue))
                    for(const auto& cell:(*tensor)->precisionValues)workflowInheritPrecision(precision,*cell);
                precision.digits=std::max({precision.digits,model.metadata.value("initial_digits",I(0)),
                                           model.metadata.value("operator_digits",I(0))});
                request["approximate"]=request.at("approximate").get<bool>()||
                    model.metadata.value("initial_approximate",false);
                request["initial"]=model.metadata.at("initial_coordinates");
                request["alpha"]=model.metadata.at("alpha");
                request["t0"]=model.metadata.at("lower_terminal");
            } else {
                auto initial=mpOdeCoordinates(*arguments[1],depth+1,precision);
                if(initial.complex||initial.entries.size()!=dimensions.size()||
                   (initial.rows>1&&initial.columns>1))
                    fail("R2560","MPFR Caputo initial data must match the ordered real coordinate layout.",span);
                if(!typedStates.empty()&&(initial.algebra||!initial.gamma.empty())) {
                    const auto& state=typedStates.front();
                    const auto compatible=typedStates.size()==1&&
                        (initial.algebra?state.value("algebra_hash",std::string{})==initial.algebra->hash():
                            !initial.gamma.empty()&&state.value("gamma",std::string{})==initial.gamma);
                    if(!compatible)
                        fail("R2560","The MPFR Caputo initial element does not match the typed model's single algebra state.",span);
                } else {
                    if(initial.algebra&&(!model.algebra||initial.algebra->hash()!=model.algebra->hash()))
                        fail("R2560","The MPFR Caputo initial element and model use incompatible algebra definitions.",span);
                    if(!initial.gamma.empty()&&!model.gamma.empty()&&initial.gamma!=model.gamma)
                        fail("R2560","The MPFR Caputo initial element and model use incompatible Pentarnion contexts.",span);
                }
                request["initial"]=std::move(initial.entries);
                request["approximate"]=initial.approximate||request.at("approximate").get<bool>();
                request["t0"]=samples.entries.front();
            }
            request["parameters"]=std::move(suppliedParameters);
            request["t1"]=samples.entries.back();
            request["steps"]=512;
            request["method"]="pece";
        }
        for(const auto& [name,value]:*fields) {
            if(name=="parameters")continue;
            if(name=="retain_checkpoint") {
                const auto count=integer(value,span);
                if(count<0||count>1)fail("R2560","retain_checkpoint is 0 or 1.",span);
                request[name]=count!=0;
            } else if(name=="max_work") {
                work=integer(value,span);
                if(work<1||work>64000000)fail("R2560","MPFR Caputo max_work supports 1..64000000.",span);
            } else if(resume) {
                if(name=="additional_steps") {
                    const auto count=integer(value,span);
                    if(count<1||count>20000)fail("R2560","MPFR Caputo additional_steps supports 1..20000.",span);
                    request["steps"]=count;
                } else if(name=="output_times") {
                    auto times=mpFractionalRuntimeVector(value,span,precision);
                    if(times.complex||times.entries.empty()||(times.rows>1&&times.columns>1))
                        fail("R2560","MPFR Caputo output times require a nonempty real vector.",span);
                    request[name]=std::move(times.entries);
                    request["approximate"]=times.approximate||request.at("approximate").get<bool>();
                } else fail("R2560","MPFR Caputo continuation cannot change option: "+name,span);
            } else if(name=="digits") {
                digits=integer(value,span);
                if(digits<2||digits>1000)fail("R2560","MPFR Caputo precision is 2..1000 decimal digits.",span);
            } else if(name=="steps"||name=="refinement"||name=="max_newton"||name=="max_halvings"||name=="unit_max_steps") {
                const auto count=integer(value,span);
                const I maximum=name=="steps"?20000:name=="refinement"?2:name=="max_newton"?128:
                    name=="max_halvings"?32:100000;
                const I minimum=name=="refinement"||name=="max_halvings"?0:1;
                if(count<minimum||count>maximum)fail("R2560","MPFR Caputo setting is outside its range: "+name,span);
                request[name]=count;
            } else if(name=="method"||name=="unit_method") {
                const auto* method=std::get_if<std::string>(&value);
                if(!method||(name=="method"?(*method!="pece"&&*method!="pi_trapezoid"):
                    (*method!="midpoint"&&*method!="radau"&&*method!="radau7")))
                    fail("R2560","Unsupported MPFR Caputo method: "+name,span);
                request[name]=*method;
            } else if(name=="alpha"||name=="t0"||name=="t1"||name=="atol"||name=="rtol") {
                if(descriptor&&(name=="alpha"||name=="t0"))
                    fail("R2560","The fractional descriptor already fixes its order and lower terminal.",span);
                std::string literal;
                const auto& optionSource=fractionalUngroup(*arguments.back());
                if(name=="alpha"&&optionSource.text=="options")
                    for(std::size_t i=0;i<optionSource.argumentNames.size()&&i<optionSource.children.size();++i)
                        if(optionSource.argumentNames[i]=="alpha")
                            if(auto text=fractionalLiteral(*optionSource.children[i]))literal=std::move(*text);
                request[name]=literal.empty()?liftedScalar(value,name):literal;
            } else fail("R2560","Unknown MPFR Caputo option: "+name,span);
        }
        if(!request.contains("alpha")||(resume&&!request.contains("steps")))
            fail("R2560",resume?"MPFR Caputo continuation requires additional_steps.":
                                "Supply one common real Caputo order using alpha.",span);
        if(!digits)digits=std::max<I>(50,precision.digits);
        request["digits"]=digits;
        if(!request.contains("retain_checkpoint"))request["retain_checkpoint"]=false;
        const auto nativeBudget=std::min<std::uint64_t>(static_cast<std::uint64_t>(work),options_.maxNativeOperations);
        request["work_budget"]=nativeBudget;
        const auto response=workflowInvoke(request,span,nativeBudget);
        const auto dimension=response.at("columns").get<std::size_t>();
        const auto rows=response.at("rows").get<std::size_t>();
        if(dimension!=dimensions.size()||response.at("times").size()!=rows||
           response.at("entries").size()!=rows*dimension||response.at("rhs_values").size()!=rows*dimension)
            fail("R2560","The MPFR Caputo backend returned an incomplete coordinate array.",span);
        const auto points=[&](const char* key,std::size_t width) {
            SymbolicData data;
            data.type=Type::SymbolicMatrix;
            data.entries=response.at(key).get<std::vector<std::string>>();
            data.rows=data.entries.empty()?0:data.entries.size()/width;
            data.columns=data.entries.empty()?0:width;
            workflowSetPointPolicy(data,digits);
            return Value(workflowStore(std::move(data),span,false));
        };
        const auto point=[&](const char* key) {
            SymbolicData data;
            if(response.at(key).is_string())data.entries={response.at(key).get<std::string>()};
            else {data.columns=0;data.metadata["advanced_value_state"]="unavailable";}
            workflowSetPointPolicy(data,digits);
            return Value(workflowStore(std::move(data),span,false));
        };
        std::map<std::string,Value> history;
        if(!response.at("history").is_null()) {
            SymbolicJson retained{{"model_identity",modelIdentity},{"history",response.at("history")}};
            for(const auto* key:{"initial","alpha","t0","digits","method","parameters","approximate",
                                "max_newton","max_halvings","atol","rtol"})
                if(request.contains(key))retained[key]=request.at(key);
            auto bytes=retained.dump();
            if(bytes.size()>1950000)
                fail("R1005","The encoded MPFR Caputo checkpoint exceeds its byte ceiling.",span);
            const auto checksum=ode::detail::sha256(bytes);
            history={{"format",std::string("PentarnionMPFRCaputoCheckpoint-v1")},
                     {"sha256",checksum},{"payload",std::move(bytes)}};
        }
        const auto retainedBytes=history.empty()?0:std::get<std::string>(history.at("payload")).size();
        const auto refinement=response.at("refinement_grids").get<std::vector<double>>();
        std::map<std::string,Value> result{
            {"format",std::string("PentarnionMPFRCaputoRun-v1")},{"t",points("times",1)},
            {"values",points("entries",dimension)},{"rhs_values",points("rhs_values",dimension)},
            {"refinement_maxima",points("refinement_maxima",dimension)},
            {"refinement_scaled_maxima",points("refinement_scaled_maxima",dimension)},
            {"refinement_grids",numericResult(refinement,refinement.size(),1,1,span)},
            {"lower_terminal",point("t0_point")},{"last_accepted_time",point("last_time")},{"h",point("step")},
            {"alpha",request.at("alpha").get<std::string>()},{"alpha_point",point("alpha_point")},
            {"state_names",SymbolicJson(coordinateNames).dump()},{"dimension",I(dimension)},
            {"requested_steps",request.at("steps").get<I>()},{"digits",digits},
            {"model_identity",modelIdentity},{"checkpoint",makeRecord(std::move(history),span)},
            {"checkpoint_bytes",I(retainedBytes)},
            {"completed",I(response.at("completed").get<bool>())},
            {"approximate_input",I(response.at("input_approximate").get<bool>())}
        };
        for(const auto* field:{"operator","requested_method","actual_method","backend","status","evidence",
                              "interpolation","diagnostic","refinement_status","jacobian_source","checkpoint_status"})
            result.emplace(field,response.at(field).get<std::string>());
        for(const auto* field:{"accepted_steps","field_evaluations","jacobian_evaluations","nonlinear_iterations",
                               "nonlinear_convergences","history_work","estimated_history_work","bits",
                               "interpolated_samples","retained_cells"})
            result.emplace(field,response.value(field,I(0)));
        return makeRecord(std::move(result),span);
    }
