    std::optional<Type> checkFractionalCall(const ExprPtr& value) {
        const bool resume=value->text=="fderesume";
        if(!resume&&value->text!="fdesolve")return {};
        const auto count=value->children.size();
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||count!=3||
           (value->children[0]->type!=Type::Function&&value->children[0]->type!=Type::OdeModel)||
           value->children[2]->type!=Type::Record||(resume&&value->children[1]->type!=Type::Record)) {
            add("E2670",resume?"Use fderesume(model,checkpoint,options(additional_steps=...)).":
                "Use fdesolve(model,initial,options(alpha=...,t1=...,steps=...)).",value->span);
            return Type::Invalid;
        }
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* key:{"t","values","rhs_values","state_widths","parameter_coordinates",
                             "refinement_grids","refinement_discrepancies","refinement_scaled"})
            schema->fields.push_back({key,Type::RealMatrix,{}});
        for(const auto* key:{"alpha","lower_terminal","h","last_time","scaled_residual","scaled_correction"})
            schema->fields.push_back({key,Type::Real,{}});
        for(const auto* key:{"dimension","requested_steps","accepted_steps","completed","rhs_evaluations",
                             "jacobian_evaluations","nonlinear_iterations","rejected_trials","history_operations",
                             "native_operations","history_coordinates","refinement_completed","refinement_met",
                             "output_times_truncated","checkpoint_available"})
            schema->fields.push_back({key,Type::Integer,{}});
        for(const auto* key:{"state_names","coordinate_layout","model_identity","operator","alpha_source","status",
                             "evidence","method","actual_method","backend","interpolation","jacobian"})
            schema->fields.push_back({key,Type::String,{}});
        schema->fields.push_back({"checkpoint",Type::Record,{}});
        value->schema=std::move(schema);
        return Type::Record;
    }
