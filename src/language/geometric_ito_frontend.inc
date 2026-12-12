    std::optional<Type> checkGeometricItoCall(const ExprPtr& value) {
        if(value->text!="sdesolve_geometric")return {};
        const auto invalid=[&](const char* message) {
            add("E2664",message,value->span);
            return Type::Invalid;
        };
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||value->children.size()!=4)
            return invalid("Use sdesolve_geometric(rate,volatility,initial,options(...)) in language 0.2.");
        for(std::size_t i=0;i<3;++i)
            if(!scalarType(value->children[i]->type))
                return invalid("Geometric Itô coefficients and initial state must be real scalar values.");
        if(value->children[3]->type!=Type::Record)
            return invalid("Geometric Itô settings require an options record.");
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* field:{"t","values","terminal","brownian_terminal"})
            schema->fields.push_back({field,Type::RealMatrix,{}});
        for(const auto* field:{"seed","steps","paths","time_updates","sample_variance_available"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"duration","sample_mean","sample_variance","analytical_mean","analytical_variance"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"method","status"})schema->fields.push_back({field,Type::String,{}});
        value->schema=std::move(schema);
        return Type::Record;
    }
