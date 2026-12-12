    std::optional<Type> checkNonlinearDelayCall(const ExprPtr& value) {
        const bool variable=value->text=="ddesolve_variable";
        const bool neutral=value->text=="ddesolve_neutral_native";
        const bool stateDependent=value->text=="ddesolve_state"||neutral;
        if(value->text!="ddesolve"&&!variable&&!stateDependent)return {};
        const std::size_t historyIndex=stateDependent?2u:1u;
        const auto settingsIndex=historyIndex+1+static_cast<std::size_t>(neutral);
        const auto invalid=[&](const char* text) {
            add("E2660",text,value->span);
            return Type::Invalid;
        };
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||value->children.size()!=settingsIndex+1)
            return invalid(neutral?"Use ddesolve_neutral_native(rhs,lags,history,history_derivatives,options(...)).":stateDependent?"Use ddesolve_state(rhs,lag_or_tuple,history,options(duration=...,step=...,min_delay=...,max_delay=...)).":
                variable?"Use ddesolve_variable(rhs,history,options(delay_schedule=...,step=...)).":
                "Use ddesolve(rhs,history,options(delay=...,steps=...)) with positional arguments.");
        if(value->children[0]->type!=Type::Function||value->children[settingsIndex]->type!=Type::Record)
            return invalid("Supply a checked function handle and a delay options record.");
        if(stateDependent) {
            const auto& lags=value->children[1];
            const bool fixed=neutral&&(lags->type==Type::Integer||lags->type==Type::Real||
                lags->type==Type::RealMatrix);
            if(lags->type!=Type::Function&&lags->type!=Type::Tuple&&!fixed)
                return invalid("Use a native lag handle or tuple. Neutral equations also accept constant lags.");
            if(lags->type==Type::Tuple&&lags->schema) {
                const auto& elements=lags->schema->elements;
                if(elements.empty()||elements.size()>8||!std::ranges::all_of(elements,[&](const auto& item) {
                    return item.type==Type::Function||(neutral&&(item.type==Type::Real||item.type==Type::Integer));
                }))return invalid("Use checked lag functions. A neutral lag tuple may also contain real constants.");
                if(neutral&&std::ranges::none_of(elements,[](const auto& item){return item.type==Type::Function;}))
                    return invalid("Use a real vector for entirely constant lags.");
            }
        }
        const auto history=value->children[historyIndex]->type;
        if(history!=Type::RealMatrix&&history!=Type::PentarnionMatrix&&history!=Type::Function)
            return invalid("Use real coordinate rows, a Pentarnion history column, or a native history function.");
        if(neutral) {
            const auto slopeHistory=value->children[historyIndex+1]->type;
            if(history==Type::Function?slopeHistory!=Type::String:
                slopeHistory!=Type::RealMatrix&&slopeHistory!=Type::PentarnionMatrix)
                return invalid("Use aligned state and derivative history rows, or a native history followed by \"automatic\".");
        }
        auto schema=std::make_shared<ValueSchema>();
        if(neutral) {
            schema->fields.push_back({"sampled_neutral_gain",Type::Real,{}});
            schema->fields.push_back({"neutral_gain_limit",Type::Real,{}});
        }
        for(const auto* field:{"t","values","derivatives","potential_breakpoints","initial_derivative_jump"})
            schema->fields.push_back({field,Type::RealMatrix,{}});
        for(const auto* field:{"dimension","steps","steps_per_delay","history_rows","native_operations","rhs_evaluations","cache_hit"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"delay","step_size","gamma"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"status","method","history_source","history_interpolation","solution_interpolation",
                               "cache_key","history_cache_key","algebra_id","algebra_hash"})
            schema->fields.push_back({field,Type::String,{}});
        if(variable||stateDependent)
            for(const auto* field:{"minimum_delay","maximum_delay"})
                schema->fields.push_back({field,Type::Real,{}});
        if(stateDependent) {
            for(const auto* field:{"lags","lag_lower_bounds","lag_upper_bounds","events","event_evidence"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            schema->fields.push_back({"lag_count",Type::Integer,{}});
            schema->fields.push_back({"lag_evaluations",Type::Integer,{}});
            schema->fields.push_back({"lag_cache_key",Type::String,{}});
            schema->fields.push_back({"lag_cache_hit",Type::Integer,{}});
            schema->fields.push_back({"events_aligned",Type::Integer,{}});
            schema->fields.push_back({"event_count",Type::Integer,{}});
            schema->fields.push_back({"event_search",Type::String,{}});
            schema->fields.push_back({"event_rate_evaluations",Type::Integer,{}});
        }
        value->schema=std::move(schema);
        return Type::Record;
    }
