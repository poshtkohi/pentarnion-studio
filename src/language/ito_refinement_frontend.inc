    std::optional<Type> checkItoRefinementCall(const ExprPtr& value) {
        if(value->text!="sdesolve_ito_refine")return {};
        const auto numeric=[](Type type){return scalarType(type)||type==Type::RealMatrix||rangeType(type);};
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||value->children.size()!=4||
           !numeric(value->children[0]->type)||!numeric(value->children[1]->type)||
           !scalarType(value->children[2]->type)||value->children[3]->type!=Type::Record) {
            add("E2664","Use sdesolve_ito_refine(drift_coefficients,diffusion_coefficients,initial,options(...)) in language 0.2.",value->span);
            return Type::Invalid;
        }
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* field:{"terminal","brownian_terminal","summary","paired","grid_steps","reference_terminal",
                               "reference_errors","drift_coefficients","diffusion_coefficients","ito_drift_coefficients"})
            schema->fields.push_back({field,Type::RealMatrix,{}});
        for(const auto* field:{"fine_steps","paths","first_path","seed","threads_used","time_updates",
                               "native_operations","strong_order_available","sample_variance_available","reference_available"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"initial","duration","strong_order","reference_mean"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"method","interpretation","reference_model","stream_family"})
            schema->fields.push_back({field,Type::String,{}});
        value->schema=std::move(schema);
        return Type::Record;
    }
