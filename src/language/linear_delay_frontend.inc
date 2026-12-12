    std::optional<Type> checkLinearDelayCall(const ExprPtr& value) {
        const bool neutral=value->text=="ddesolve_neutral";
        if(value->text!="ddesolve_linear"&&!neutral)return {};
        const auto invalid=[&](const char* text){
            add("E2660",text,value->span);
            return Type::Invalid;
        };
        const auto coefficientCount=neutral?3u:2u, historyCount=neutral?2u:1u;
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||
           value->children.size()!=coefficientCount+historyCount+1)
            return invalid(neutral?"Use ddesolve_neutral(A,B,C,history,history_derivatives,options(...)).":
                "Use ddesolve_linear(A,B,history,options(...)) in language 0.2.");
        for(std::size_t i=0;i<coefficientCount;++i)
            if(!scalarType(value->children[i]->type)&&value->children[i]->type!=Type::RealMatrix)
                return invalid("The delay coefficient matrices must be real.");
        for(std::size_t i=coefficientCount;i<coefficientCount+historyCount;++i)
            if(value->children[i]->type!=Type::RealMatrix)
                return invalid("Supply real history matrices.");
        if(value->children.back()->type!=Type::Record)
            return invalid("Supply a delay options record.");
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* field:{"t","values","derivatives","potential_breakpoints","initial_derivative_jump"})
            schema->fields.push_back({field,Type::RealMatrix,{}});
        for(const auto* field:{"dimension","steps","steps_per_delay","history_rows","native_operations"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"delay","step_size","step_operator_scale"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"status","method","history_interpolation","solution_interpolation"})
            schema->fields.push_back({field,Type::String,{}});
        if(neutral)schema->fields.push_back({"neutral_norm",Type::Real,{}});
        value->schema=std::move(schema);
        return Type::Record;
    }

