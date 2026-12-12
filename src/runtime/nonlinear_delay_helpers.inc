    std::optional<Value> nonlinearDelayCall(const Expr& expression,const std::vector<Value>& arguments) {
        const bool variable=expression.text=="ddesolve_variable";
        const bool neutral=expression.text=="ddesolve_neutral_native";
        const bool stateDependent=expression.text=="ddesolve_state"||neutral;
        if(expression.text!="ddesolve"&&!variable&&!stateDependent)return {};
        const std::size_t historyIndex=stateDependent?2u:1u;
        const auto settingsIndex=historyIndex+1+static_cast<std::size_t>(neutral);
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()!=settingsIndex+1)fail("R2660",neutral?
            "Use ddesolve_neutral_native(rhs,lags,history,history_derivatives,options(...)).":stateDependent?
            "Use ddesolve_state(rhs,lag_or_tuple,history,options(duration=...,step=...,min_delay=...,max_delay=...)).":
            variable?"Use ddesolve_variable(rhs,history,options(delay_schedule=...,step=...)).":
            "Use ddesolve(rhs,history,options(delay=...,steps=...)).",span);
        const auto* settings=recordFields(arguments[settingsIndex]);
        if(!settings)fail("R2660","Delay integration requires a settings record.",span);
        const bool fixedNeutral=neutral&&!std::holds_alternative<FunctionValue>(arguments[1])&&
            !std::holds_alternative<TupleValue>(arguments[1]);
        std::vector<double> fixedLags;
        if(fixedNeutral) {
            const auto data=numericArray(arguments[1],span);
            if(data.logical||data.components!=1||(data.rows>1&&data.columns>1)||
               data.values.empty()||data.values.size()>ode::delay::maximumStateDependentLags)
                fail("R2660","Supply one to eight constant positive lags.",span);
            fixedLags=data.values;
            if(settings->contains("min_delay")||settings->contains("max_delay")||settings->contains("delay_parameters"))
                fail("R2660","Constant lags determine their own bounds and take no delay_parameters.",span);
        }
        if(stateDependent) {
            for(const auto* field:{"duration","step","min_delay","max_delay"}) {
                if(fixedNeutral&&(std::string_view(field)=="min_delay"||std::string_view(field)=="max_delay"))continue;
                if(!settings->contains(field))
                    fail("R2660",std::string("Delay integration requires ")+field+'.',span);
            }
        } else if(variable?(!settings->contains("delay_schedule")||!settings->contains("step")):
                           (!settings->contains("delay")||!settings->contains("steps"))) {
            fail("R2660",variable?"Variable delay integration requires delay_schedule and step.":
                "Nonlinear delay integration requires delay and steps.",span);
        }
        const auto option=[&](const char* name) -> const Value* {
            const auto found=settings->find(name);
            return found==settings->end()?nullptr:&found->second;
        };
        const auto count=[&](const char* name,I fallback,I maximum) {
            const auto* configured=option(name);
            const auto value=configured?integer(*configured,span):fallback;
            if(value<1||value>maximum)fail("R2660",std::string(name)+" is outside its supported integer range.",span);
            return static_cast<std::size_t>(value);
        };
        for(const auto& [name,argument]:*settings) {
            (void)argument;
            const bool common=name=="t0"||name=="max_native_operations"||name=="parameters"||
                name=="history_parameters"||name=="history_samples";
            const bool selected=stateDependent?
                (name=="duration"||name=="step"||name=="min_delay"||name=="max_delay"||
                 name=="max_steps"||name=="delay_parameters"||name=="align_events"||
                 name=="event_tolerance"||name=="event_scan_substeps"||name=="event_search"||
                 name=="event_contact_tolerance"):
                variable?(name=="delay_schedule"||name=="step"||name=="max_steps"):
                (name=="delay"||name=="steps"||name=="steps_per_delay");
            const bool neutralSetting=neutral&&(name=="neutral_gain_limit"||name=="compatibility_tolerance");
            if(!common&&!selected&&!neutralSetting)fail("R2660","Unsupported nonlinear delay setting "+name+'.',span);
        }

        const auto namedFunction=[&](const Value& value) {
            const auto* function=std::get_if<FunctionValue>(&value);
            if(!function||!function->definition||!function->builtin.empty())
                fail("R2660","Delay callbacks must be declared, checked native-compatible functions.",span);
            return function->definition;
        };
        std::span<const Value> lagEntries;
        std::vector<std::optional<double>> constantTerms;
        if(stateDependent&&!fixedNeutral) {
            if(const auto* tuple=std::get_if<TupleValue>(&arguments[1]))
                lagEntries=(*tuple)->values;
            else lagEntries=std::span<const Value>(&arguments[1],1);
            if(lagEntries.empty()||lagEntries.size()>ode::delay::maximumStateDependentLags)
                fail("R2660","Supply one to eight checked lag entries.",span);
            constantTerms.resize(lagEntries.size());
            if(neutral) {
                for(std::size_t i=0;i<lagEntries.size();++i) {
                    const auto& entry=lagEntries[i];
                    if(std::holds_alternative<I>(entry)||std::holds_alternative<double>(entry))
                        constantTerms[i]=real(entry,span);
                }
                if(std::ranges::all_of(constantTerms,[](const auto& item){return item.has_value();}))
                    fail("R2660","Use a real vector for entirely constant lags.",span);
            }
        }
        const auto lagCount=fixedNeutral?fixedLags.size():stateDependent?lagEntries.size():1;
        const auto delayedBlocks=lagCount*(neutral?2u:1u);
        const auto definition=namedFunction(arguments[0]);
        if(definition->parameters.size()<2+delayedBlocks||definition->parameters[0].type!=Type::Real)
            fail("R2660",neutral?
                "The neutral RHS starts with real time, present state, delayed states, then delayed derivatives in lag order.":
                "The delay RHS begins with real time, the present state and one delayed state per lag.",span);
        const auto state=nativeParameter(*definition,1,span);
        if(state.type!=Type::Real&&state.type!=Type::Complex&&state.type!=Type::Pentarnion&&state.type!=Type::Element)
            fail("R2660","Use one real, complex, Pentarnion or declared algebra element as the delay state.",span);
        const auto algebra=state.type==Type::Element?state.schema->algebra:UniversalDefinition{};
        const auto matching=[&](Type type,const auto& schema) {
            return type==state.type&&(!algebra||(schema&&schema->algebra&&schema->algebra->hash()==algebra->hash()));
        };
        for(std::size_t i=0;i<delayedBlocks;++i) {
            const auto delayed=nativeParameter(*definition,2+i,span);
            if(!matching(delayed.type,delayed.schema))
                fail("R2660","Every delayed state or derivative must match the present state and its algebra.",span);
        }
        if(!matching(definition->result,definition->resultSchema))
            fail("R2660","The delay RHS result must match the present state and its algebra.",span);

        ode::delay::VariableRequest request;
        ode::delay::StateDependentRequest stateRequest;
        ode::delay::NonlinearNeutralRequest neutralRequest;
        request.dimension=language::coordinateWidth(state.type,state.schema);
        std::vector<double> schedule,lagMinimum,lagMaximum;
        if(stateDependent) {
            for(std::size_t i=0;i<lagEntries.size();++i) {
                if(constantTerms[i])continue;
                const auto lagDefinition=namedFunction(lagEntries[i]);
                if(lagDefinition->parameters.size()<2||lagDefinition->parameters[0].type!=Type::Real||
                   lagDefinition->result!=Type::Real)
                    fail("R2660","Each lag callback begins with real time and the current state, and returns one real lag.",span);
                const auto lagState=nativeParameter(*lagDefinition,1,span);
                if(!matching(lagState.type,lagState.schema))
                    fail("R2660","Each lag callback's current state must match the RHS state and algebra.",span);
            }
            const auto bounds=[&](const char* key) {
                auto array=numericArray(*option(key),span);
                if(array.logical||array.components!=1||(array.rows>1&&array.columns>1)||array.values.size()!=lagCount)
                    fail("R2660",std::string(key)+" requires one real entry per lag callback.",span);
                return std::move(array.values);
            };
            stateRequest.duration=real(*option("duration"),span);
            stateRequest.maximumStep=real(*option("step"),span);
            stateRequest.maximumSteps=count("max_steps",99'999,99'999);
            const auto alignment=option("align_events")?integer(*option("align_events"),span):0;
            if(alignment!=0&&alignment!=1)fail("R2660","Use align_events=0 or 1.",span);
            stateRequest.alignEvents=alignment!=0;
            if(!alignment&&(option("event_tolerance")||option("event_scan_substeps")||
                           option("event_search")||option("event_contact_tolerance")))
                fail("R2660","Delay event search options require align_events=1.",span);
            if(const auto* search=option("event_search")) {
                const auto* mode=std::get_if<std::string>(search);
                if(!mode||(*mode!="bracketed"&&*mode!="stationary"))
                    fail("R2660","Use event_search=\"bracketed\" or \"stationary\".",span);
                if(*mode=="stationary")stateRequest.eventSearch=ode::delay::DelayEventSearch::Stationary;
            }
            if(const auto* tolerance=option("event_contact_tolerance")) {
                if(stateRequest.eventSearch!=ode::delay::DelayEventSearch::Stationary)
                    fail("R2660","event_contact_tolerance requires event_search=\"stationary\".",span);
                stateRequest.eventContactTolerance=real(*tolerance,span);
                if(!std::isfinite(stateRequest.eventContactTolerance)||stateRequest.eventContactTolerance<=0)
                    fail("R2660","Use a finite positive event_contact_tolerance.",span);
            }
            if(const auto* tolerance=option("event_tolerance")) {
                stateRequest.eventTolerance=real(*tolerance,span);
                if(!std::isfinite(stateRequest.eventTolerance)||stateRequest.eventTolerance<=0||
                   stateRequest.eventTolerance>stateRequest.maximumStep/4)
                    fail("R2660","Use a positive event_tolerance no larger than step/4.",span);
            }
            stateRequest.eventScanSubsteps=count("event_scan_substeps",8,64);
            lagMinimum=fixedNeutral?fixedLags:bounds("min_delay");
            lagMaximum=fixedNeutral?fixedLags:bounds("max_delay");
            for(std::size_t i=0;i<constantTerms.size();++i) {
                if(constantTerms[i]&&
                   (*constantTerms[i]!=lagMinimum[i]||*constantTerms[i]!=lagMaximum[i]))
                    fail("R2660","In a mixed lag tuple, set both bounds of each constant lag to its value.",span);
            }
            if(!std::isfinite(stateRequest.duration)||stateRequest.duration<=0||
               !std::isfinite(stateRequest.maximumStep)||stateRequest.maximumStep<=0)
                fail("R2660","Use a finite positive duration and step.",span);
            for(std::size_t i=0;i<lagCount;++i)
                if(!(stateRequest.maximumStep<=lagMinimum[i]&&lagMinimum[i]<=lagMaximum[i]))
                    fail("R2660","For every lag use 0 < step <= min_delay <= max_delay.",span);
            request.delay=*std::max_element(lagMaximum.begin(),lagMaximum.end());
        } else if(variable) {
            auto table=numericArray(*option("delay_schedule"),span);
            if(table.components!=1||table.logical||table.columns!=2||table.rows<2||table.rows>1024||
               table.values.front()!=0)
                fail("R2660","Delay schedule requires 2 to 1024 real [elapsed time, lag] rows starting at zero.",span);
            schedule=std::move(table.values);
            request.schedule=schedule;
            request.delay=schedule[1];
            request.maximumStep=real(*option("step"),span);
            request.maximumSteps=count("max_steps",99'999,99'999);
            if(!(request.maximumStep>0)||!std::isfinite(request.maximumStep))
                fail("R2660","Variable delay requires a finite positive step.",span);
            for(std::size_t row=0;row<table.rows;++row) {
                const auto elapsed=schedule[2*row],lag=schedule[2*row+1];
                if(!std::isfinite(elapsed)||!std::isfinite(lag)||lag<request.maximumStep||
                   (row&&!(elapsed>schedule[2*row-2]&&
                           static_cast<long double>(elapsed)-lag>
                               static_cast<long double>(schedule[2*row-2])-schedule[2*row-1])))
                    fail("R2660","Delay schedule times and delayed arguments must strictly increase, and lags must be at least step.",span);
            }
        } else {
            request.steps=count("steps",0,99'999);
            request.delay=real(*option("delay"),span);
        }
        request.t0=option("t0")?real(*option("t0"),span):0;
        if(!request.dimension||request.dimension>32||!std::isfinite(request.delay)||request.delay<=0||
           !std::isfinite(request.t0))
            fail("R2660","The nonlinear delay requires a finite positive delay, a finite t0 and 1 to 32 real state coordinates.",span);
        request.maximumCoordinates=std::min<std::size_t>({1'000'000,options_.maxMatrixElements,options_.maxMatrixCoordinates});
        const auto hostWork=std::min<std::uint64_t>(options_.maxNativeOperations,INT64_MAX);
        request.maximumWork=count("max_native_operations",I(hostWork),I(hostWork));
        request.cancelled=[&] {return options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed);};
        std::uint64_t work=0;
        request.charge=[&](std::size_t amount) {
            if(work>request.maximumWork||amount>request.maximumWork-work)
                fail("R1005","Nonlinear delay integration and compiled callbacks exceeded the native work budget.",span);
            work+=amount;
            chargeNumericWork(stateDependent&&amount?1+(amount-1)/64:amount,span);
        };
        auto native=derivativeNativeOptions(span);
        native.chargeOperations=request.charge;
        const auto pack=[&](const Value& callable,const Value& point,const Value* parameters) {
            std::map<std::string,Value> fixed;
            if(parameters)fixed.emplace("parameters",*parameters);
            return derivativeInput(callable,point,&fixed,span);
        };
        const auto* lagParameters=stateDependent?option("delay_parameters"):nullptr;
        const auto* parameterTuple=lagParameters?std::get_if<TupleValue>(lagParameters):nullptr;
        if(parameterTuple) {
            const auto& records=(*parameterTuple)->values;
            if(records.size()!=lagCount||!std::ranges::all_of(records,[&](const Value& item){return recordFields(item)!=nullptr;}))
                fail("R2660","A delay_parameters tuple requires one options record per lag callback.",span);
        } else if(lagParameters&&!recordFields(*lagParameters))
            fail("R2660","Use a shared options record or a tuple of options records for delay_parameters.",span);
        const auto& historyArgument=arguments[historyIndex];
        const bool nativeHistory=std::holds_alternative<FunctionValue>(historyArgument);
        if(neutral&&nativeHistory) {
            const auto* method=std::get_if<std::string>(&arguments[historyIndex+1]);
            if(!method||*method!="automatic")
                fail("R2660","Pass \"automatic\" after a native neutral history callback.",span);
        }
        if(!nativeHistory&&(option("history_samples")||option("history_parameters")))
            fail("R2660","history_samples and history_parameters require a native history function.",span);

        std::vector<double> history;
        std::string historyKey;
        if(nativeHistory) {
            request.historyRows=count("history_samples",2,131'073);
            if(request.historyRows<2||request.historyRows>request.maximumCoordinates/request.dimension)
                fail("R2660","Use at least two native history samples within the coordinate budget.",span);
        } else {
            const auto rows=numericArray(historyArgument,span);
            const bool realRows=rows.components==1&&rows.columns==request.dimension;
            const bool pentarnionRows=state.type==Type::Pentarnion&&rows.components==5&&rows.columns==1;
            if(rows.logical||rows.rows<2||rows.rows>131'073||(!realRows&&!pentarnionRows))
                fail("R2660","History needs 2 to 131073 rows with the full declared state coordinates.",span);
            request.historyRows=rows.rows;
            history=rows.values;
        }
        std::vector<double> historyDerivatives;
        if(neutral) {
            if(!nativeHistory) {
                auto slopes=numericArray(arguments[historyIndex+1],span);
                const bool realRows=slopes.components==1&&slopes.columns==request.dimension;
                const bool pentarnionRows=state.type==Type::Pentarnion&&slopes.components==5&&slopes.columns==1;
                if(slopes.logical||slopes.rows!=request.historyRows||(!realRows&&!pentarnionRows))
                    fail("R2660","Supply derivative rows of the same coordinate shape as the history.",span);
                historyDerivatives=std::move(slopes.values);
            }
            if(const auto* limit=option("neutral_gain_limit"))neutralRequest.neutralGainLimit=real(*limit,span);
            if(const auto* tolerance=option("compatibility_tolerance"))neutralRequest.compatibilityTolerance=real(*tolerance,span);
        }
        const auto intervals=request.historyRows-1;
        if(!variable&&!stateDependent) {
            const auto alignedDefault=intervals*((64+intervals-1)/intervals);
            request.stepsPerDelay=count("steps_per_delay",I(alignedDefault),131'072);
            if(request.stepsPerDelay%intervals!=0)
                fail("R2660","steps_per_delay must be a multiple of the history interval count.",span);
        }
        if(request.historyRows>request.maximumCoordinates/request.dimension||
           request.steps+1>request.maximumCoordinates/request.dimension)
            fail("R1005","Nonlinear delay sample coordinates exceed the configured limit.",span);

        try {
            if(nativeHistory) {
                const auto historyDefinition=namedFunction(historyArgument);
                if(historyDefinition->parameters.empty()||historyDefinition->parameters[0].type!=Type::Real||
                   !matching(historyDefinition->result,historyDefinition->resultSchema))
                    fail("R2660","Native history begins with real time and returns the same declared scalar state as the RHS.",span);
                const double start=finite(static_cast<double>(static_cast<long double>(request.t0)-request.delay),span);
                if(!(start<request.t0))fail("R2660","The native history interval cannot be represented at this t0 and delay.",span);
                auto binding=pack(historyArgument,start,option("history_parameters"));
                native_functions::Callback callback(*binding.definition,native);
                if(callback.outputCount()!=request.dimension)
                    fail("R2660","Native history returned a different state width.",span);
                history.resize(request.historyRows*request.dimension);
                native_functions::DerivativeRequest historyDerivative;
                if(neutral) {
                    historyDerivative.active={0};
                    historyDerivatives.resize(history.size());
                }
                double previous=start;
                for(std::size_t row=0;row<request.historyRows;++row) {
                    if(request.cancelled())fail("R1006","Nonlinear delay history sampling cancelled.",span);
                    const long double fraction=static_cast<long double>(intervals-row)/intervals;
                    const auto time=finite(static_cast<double>(static_cast<long double>(request.t0)-fraction*request.delay),span);
                    if(row&&!(previous<time))fail("R2660","Native history sample times must increase.",span);
                    binding.flat[0]=time;
                    auto value=std::span<double>(history).subspan(row*request.dimension,request.dimension);
                    if(neutral) {
                        const auto sample=callback.evaluate(context_.gamma(),binding.flat,historyDerivative);
                        if(sample.values.size()!=value.size()||sample.columns!=1||sample.jacobian.size()!=value.size())
                            fail("R2661","The automatic history derivative layout changed.",span);
                        std::ranges::copy(sample.values,value.begin());
                        std::ranges::copy(sample.jacobian,
                            historyDerivatives.begin()+static_cast<std::ptrdiff_t>(row*request.dimension));
                    } else callback.evaluateValues(context_.gamma(),binding.flat,value);
                    previous=time;
                }
                historyKey=callback.key();
            }

            request.history=history;
            if(neutral)neutralRequest.historyDerivatives=historyDerivatives;
            const std::size_t inputWidth=1+(delayedBlocks+1)*request.dimension;
            if(inputWidth>128)
                fail("R2660","The current and delayed states exceed the native RHS input coordinate limit.",span);
            auto binding=pack(arguments[0],numericResult(std::vector<double>(inputWidth),1,inputWidth,1,span),option("parameters"));
            native_functions::Callback rhs(*binding.definition,native);
            if(rhs.outputCount()!=request.dimension)fail("R2660","The nonlinear RHS returned a different state width.",span);
            const auto bindStates=[&](double time,std::span<const double> now,std::span<const double> past) {
                binding.flat[0]=time;
                std::copy(now.begin(),now.end(),binding.flat.begin()+1);
                std::copy(past.begin(),past.end(),binding.flat.begin()+static_cast<std::ptrdiff_t>(1+request.dimension));
            };
            native_functions::DerivativeRequest neutralDerivative;
            if(neutral) {
                const auto offset=1+(lagCount+1)*request.dimension;
                for(std::size_t i=offset;i<inputWidth;++i)neutralDerivative.active.push_back(i);
                neutralRequest.neutralRhs=[&,offset](double time,std::span<const double> now,std::span<const double> past,
                                            std::span<const double> slopes,std::span<double> derivative) {
                    bindStates(time,now,past);
                    std::copy(slopes.begin(),slopes.end(),binding.flat.begin()+static_cast<std::ptrdiff_t>(offset));
                    const auto evaluated=rhs.evaluate(context_.gamma(),binding.flat,neutralDerivative);
                    if(evaluated.values.size()!=derivative.size()||evaluated.columns!=slopes.size()||
                       evaluated.jacobian.size()!=derivative.size()*slopes.size())
                        fail("R2661","The neutral callback derivative layout changed.",span);
                    std::ranges::copy(evaluated.values,derivative.begin());
                    long double gain=0;
                    for(std::size_t row=0;row<derivative.size();++row) {
                        long double rowGain=0;
                        for(std::size_t col=0;col<evaluated.columns;++col) {
                            const auto partial=evaluated.jacobian[row*evaluated.columns+col];
                            if(!std::isfinite(partial))fail("R2661","A neutral callback derivative was nonfinite.",span);
                            rowGain+=std::abs(static_cast<long double>(partial));
                        }
                        gain=std::max(gain,rowGain);
                    }
                    return finite(static_cast<double>(gain),span);
                };
            } else request.rhs=[&](double time,std::span<const double> now,std::span<const double> past,std::span<double> derivative) {
                bindStates(time,now,past);
                rhs.evaluateValues(context_.gamma(),binding.flat,derivative);
            };
            ode::delay::LinearResult result;
            double minimumDelay=0,maximumDelay=0,sampledNeutralGain=0;
            std::size_t lagEvaluations=0,eventRateEvaluations=0;
            std::vector<double> lags,events,eventEvidence;
            const bool stationary=stateRequest.eventSearch==ode::delay::DelayEventSearch::Stationary;
            std::string lagCacheKey;
            bool lagCacheHit=false;
            if(stateDependent) {
                static_cast<ode::delay::NonlinearRequest&>(stateRequest)=request;
                const auto width=1+request.dimension;
                const auto lagPoint=numericResult(std::vector<double>(width),1,width,1,span);
                std::vector<DerivativeInput> bindings;
                std::vector<native_functions::Callback> callbacks;
                std::vector<ode::delay::BoundedStateLag> terms;
                bindings.reserve(lagCount);
                callbacks.reserve(lagCount);
                terms.reserve(lagCount);
                native_functions::DerivativeRequest lagDerivative;
                if(stationary) {
                    lagDerivative.active.resize(width);
                    for(std::size_t i=0;i<width;++i)lagDerivative.active[i]=i;
                    lagDerivative.direction.resize(width);
                    lagDerivative.direction.front()=1;
                }
                lagCacheHit=!fixedNeutral;
                for(std::size_t i=0;i<lagCount;++i) {
                    if(fixedNeutral||constantTerms[i]) {
                        const auto lag=fixedNeutral?fixedLags[i]:*constantTerms[i];
                        terms.push_back({[lag](double,std::span<const double>){return lag;},lag,lag,
                            [](double,std::span<const double>,std::span<const double>){return 0.;}});
                        continue;
                    }
                    const auto* parameters=parameterTuple?&(*parameterTuple)->values[i]:lagParameters;
                    const auto callbackIndex=callbacks.size();
                    bindings.push_back(pack(lagEntries[i],lagPoint,parameters));
                    auto& lag=callbacks.emplace_back(*bindings.back().definition,native);
                    if(lag.outputCount()!=1)
                        fail("R2660","Each state-dependent lag callback must return one real lag.",span);
                    if(!lagCacheKey.empty())lagCacheKey+='\n';
                    lagCacheKey+=lag.key();
                    lagCacheHit=lagCacheHit&&lag.cacheHit();
                    terms.push_back({[&,callbackIndex](double time,std::span<const double> stateValues) {
                        auto& flat=bindings[callbackIndex].flat;
                        flat[0]=time;
                        std::copy(stateValues.begin(),stateValues.end(),flat.begin()+1);
                        double output=0;
                        callbacks[callbackIndex].evaluateValues(context_.gamma(),flat,std::span<double>(&output,1));
                        return output;
                    },lagMinimum[i],lagMaximum[i]});
                    if(stationary)terms.back().rate=[&,callbackIndex](double time,std::span<const double> stateValues,
                                                         std::span<const double> stateDerivative) {
                        auto& flat=bindings[callbackIndex].flat;
                        flat[0]=time;
                        std::copy(stateValues.begin(),stateValues.end(),flat.begin()+1);
                        std::copy(stateDerivative.begin(),stateDerivative.end(),lagDerivative.direction.begin()+1);
                        // Seed (1, y') in the physical-time and state coordinates. Parameters stay fixed.
                        return callbacks[callbackIndex].evaluate(context_.gamma(),flat,lagDerivative).jacobian.front();
                    };
                }
                stateRequest.lagTerms=terms;
                if(neutral)static_cast<ode::delay::StateDependentRequest&>(neutralRequest)=stateRequest;
                auto extended=neutral?ode::delay::solveNonlinearNeutral(neutralRequest):
                    ode::delay::solveStateDependent(stateRequest);
                sampledNeutralGain=extended.sampledNeutralGain;
                minimumDelay=*std::min_element(lagMinimum.begin(),lagMinimum.end());
                maximumDelay=request.delay;
                lagEvaluations=extended.lagEvaluations;
                lags=std::move(extended.lags);
                events=std::move(extended.events);
                eventEvidence=std::move(extended.eventEvidence);
                eventRateEvaluations=extended.eventRateEvaluations;
                result=std::move(extended);
            } else if(variable) {
                auto extended=ode::delay::solveVariable(request);
                minimumDelay=extended.minimumDelay;
                maximumDelay=extended.maximumDelay;
                result=std::move(extended);
            } else result=ode::delay::solveNonlinear(request);
            const auto samples=result.times.size();
            const auto algebraId=algebra?algebra->id():state.type==Type::Pentarnion?std::string(context_.id()):
                state.type==Type::Complex?std::string("complex"):std::string("real");
            std::map<std::string,Value> report{
                {"t",numericResult(result.times,samples,1,1,span)},
                {"values",numericResult(result.values,samples,request.dimension,1,span)},
                {"derivatives",numericResult(result.derivatives,samples,request.dimension,1,span)},
                {"potential_breakpoints",numericResult(result.breakpoints,result.breakpoints.size(),1,1,span)},
                {"initial_derivative_jump",numericResult(result.initialDerivativeJump,1,request.dimension,1,span)},
                {"dimension",I(request.dimension)},{"history_rows",I(request.historyRows)},
                {"steps",I(samples-1)},{"steps_per_delay",I(request.stepsPerDelay)},
                {"rhs_evaluations",I(result.evaluations)},{"native_operations",I(work)},
                {"delay",stateDependent?lags.front():request.delay},{"step_size",result.step},{"gamma",context_.gamma()},
                {"status",std::string("completed")},
                {"method",std::string(neutral?(stateRequest.alignEvents?
                    "event_aligned_nonlinear_neutral_rk4":"nonlinear_neutral_method_of_steps_rk4"):
                    stateRequest.alignEvents?"event_aligned_state_dependent_rk4":
                    stateDependent?"state_dependent_method_of_steps_rk4":
                    variable?"breakpoint_aligned_variable_delay_rk4":"fixed_step_method_of_steps_rk4")},
                {"history_source",std::string(nativeHistory?(neutral?"compiled_with_automatic_derivative":
                    "compiled_function"):"sample_rows")},
                {"history_interpolation",std::string(neutral?"cubic_hermite_with_derivatives":"piecewise_linear")},
                {"solution_interpolation",std::string(variable||stateDependent?"cubic_hermite":"cubic_hermite_midpoints")},
                {"cache_key",rhs.key()},{"cache_hit",I(rhs.cacheHit())},{"history_cache_key",std::move(historyKey)},
                {"algebra_id",algebraId},{"algebra_hash",algebra?algebra->hash():std::string()}
            };
            if(neutral) {
                report["sampled_neutral_gain"]=sampledNeutralGain;
                report["neutral_gain_limit"]=neutralRequest.neutralGainLimit;
            }
            if(variable||stateDependent) {
                report["minimum_delay"]=minimumDelay;
                report["maximum_delay"]=maximumDelay;
            }
            if(stateDependent) {
                report["lags"]=numericResult(lags,samples,lagCount,1,span);
                report["lag_lower_bounds"]=numericResult(lagMinimum,1,lagCount,1,span);
                report["lag_upper_bounds"]=numericResult(lagMaximum,1,lagCount,1,span);
                report["lag_count"]=I(lagCount);
                report["lag_evaluations"]=I(lagEvaluations);
                report["lag_cache_key"]=std::move(lagCacheKey);
                report["lag_cache_hit"]=I(lagCacheHit);
                report["events_aligned"]=I(stateRequest.alignEvents);
                report["event_count"]=I(events.size()/3);
                report["events"]=numericResult(events,events.size()/3,3,1,span);
                report["event_search"]=std::string(stationary?"stationary":stateRequest.alignEvents?"bracketed":"disabled");
                report["event_evidence"]=numericResult(eventEvidence,eventEvidence.size()/3,3,1,span);
                report["event_rate_evaluations"]=I(eventRateEvaluations);
            }
            return makeRecord(std::move(report),span);
        } catch(const ode::delay::Error& error) {
            using Kind=ode::delay::ErrorKind;
            const auto code=error.kind==Kind::Resource?"R1005":
                error.kind==Kind::Cancelled?"R1006":error.kind==Kind::Arithmetic?"R2661":"R2660";
            fail(code,error.what(),span);
        } catch(const ode::OdeError& error) {
            fail(request.cancelled()?"R1006":error.code,error.what(),span);
        }
    }
