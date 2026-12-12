    std::optional<Type> checkLinearItoCall(const ExprPtr& value) {
        if(value->text!="sdesolve_linear")return {};
        const auto invalid=[&](const char* text) {
            add("E2664",text,value->span);
            return Type::Invalid;
        };
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||value->children.size()!=5)
            return invalid("Use sdesolve_linear(rate,offset,diffusion,initial,options(...)) with positional arguments in language 0.2.");
        for(std::size_t i=0;i<4;++i)
            if(!scalarType(value->children[i]->type))
                return invalid("Linear Itô coefficients and initial state must be real scalars.");
        if(value->children[4]->type!=Type::Record)
            return invalid("Linear Itô settings require an options record.");
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* field:{"terminal","coarse_terminal"})
            schema->fields.push_back({field,Type::RealMatrix,{}});
        for(const auto* field:{"seed","paths","steps","time_updates","sample_variance_available"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"duration","step_size","sample_mean","sample_variance","analytical_mean","analytical_variance",
                              "euler_population_mean","euler_population_variance","coarse_fine_rms",
                              "fine_amplification","coarse_amplification"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"method","status"})
            schema->fields.push_back({field,Type::String,{}});
        value->schema=std::move(schema);
        return Type::Record;
    }

