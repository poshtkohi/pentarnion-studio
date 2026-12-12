    std::optional<Type> checkSampledPassageCall(const ExprPtr& value) {
        if(value->text!="sde_passage")return {};
        const auto invalid=[&](const char* text) {
            add("E2666",text,value->span);
            return Type::Invalid;
        };
        const auto& operands=value->children;
        const auto count=operands.size();
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||(count!=3&&count!=4))
            return invalid("Use sde_passage(time,paths,threshold[,options(...)]) in language 0.2.");
        const auto realSample=[](Type type) {
            return scalarType(type)||type==Type::RealMatrix||type==Type::LogicalMatrix||
                type==Type::RealSeries||rangeType(type);
        };
        if(!realSample(operands[0]->type)||!realSample(operands[1]->type)||!scalarType(operands[2]->type)||
           (count==4&&operands[3]->type!=Type::Record))
            return invalid("Use real sample times and paths, a real scalar threshold and optional settings.");

        auto schema=std::make_shared<ValueSchema>();
        for(const auto* field:{"first_hit_index","event_or_censor_time"})
            schema->fields.push_back({field,Type::RealMatrix,{}});
        schema->fields.push_back({"hit",Type::LogicalMatrix,{}});
        for(const auto* field:{"event_count","censored_count","path_count","sample_count"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"probability","probability_lower","probability_upper","confidence","threshold",
                              "initial_time","observation_time"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"direction","interval_method","event_contract","independence_assumption","discretization"})
            schema->fields.push_back({field,Type::String,{}});
        value->schema=std::move(schema);
        return Type::Record;
    }
