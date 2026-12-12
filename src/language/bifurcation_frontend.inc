    std::optional<Type> checkBifurcationCall(const ExprPtr& value){
        if(value->text!="refinebifurcation")return {};
        bool valid=true;auto require=[&](bool okay,const char* text){if(!okay){add("E2054",text,value->span);valid=false;}};const auto count=value->children.size();require(m_options.languageVersion=="0.2","Bifurcation refinement requires language0.2.");require(!hasNamedArguments(value),"Use positional model/seed arguments and a typed options record.");require(count==3,"Use refinebifurcation(model,seed,options(kind=...,parameter=...,parameters=...)).");
        if(count>=1)require(value->children[0]->type==Type::OdeModel,"Refinement requires a checked explicit ODE model.");
        if(count>=2){const auto type=value->children[1]->type;require(scalarType(type)||type==Type::Pentarnion||matrixType(type)||rangeType(type)||type==Type::Tuple,"A seed must contain every real/Pentarnion state coordinate.");}
        if(count>=3)require(value->children[2]->type==Type::Record,"Refinement options require a record.");
        auto schema=std::make_shared<ValueSchema>();auto fields=[&](std::initializer_list<const char*> names,Type type){for(const auto* key:names)schema->fields.push_back({key,type,{}});};fields({"kind","parameter_name","cache_key","derivative_cache_key","request_hash","corrector_derivatives","crossing_kind","status","message","state_names","source_hash","history_columns"},Type::String);fields({"parameter_coordinate","converged","simple","transverse","criticality_computed","nondegenerate","step_refined","other_critical_modes","iterations","evaluations","steps","rhs_evaluations","native_operations","cache_hit","dimension","threads_used","fundamental_period_verified"},Type::Integer);fields({"parameter","frequency","linear_period","period","residual","critical_real","critical_imag","crossing_derivative","quadratic_coefficient","fd_step_difference","neutral_error","amplitude","gamma"},Type::Real);fields({"x","parameter_values","initial","initial_parameter_values","vector_real","vector_imag","matrix","spectrum_real","spectrum_imag","history","state_widths"},Type::RealMatrix);fields({"settings","parameter_layout"},Type::Record);
        const auto addFields=[](ValueSchema& target,std::initializer_list<const char*> names,Type type){
            for(const auto* key:names)target.fields.push_back({key,type,{}});
        };
        auto hopf=std::make_shared<ValueSchema>();
        addFields(*hopf,{"criticality","message","evidence","third_derivative_cache_key","numerical_domain","normalization"},Type::String);
        addFields(*hopf,{"computed","orbit_parameter_direction"},Type::Integer);
        addFields(*hopf,{"first_lyapunov_coefficient","sign_tolerance","phase_difference","eigenpair_residual",
            "eigenpair_condition","minimum_solve_rcond"},Type::Real);
        auto orbit=std::make_shared<ValueSchema>();
        addFields(*orbit,{"status","message"},Type::String);
        addFields(*orbit,{"seed_parameter","seed_period","period","closure_residual","neutral_error"},Type::Real);
        addFields(*orbit,{"seed_state","x","multipliers_real","multipliers_imag"},Type::RealMatrix);
        hopf->fields.push_back({"orbit",Type::Record,std::move(orbit)});
        schema->fields.push_back({"hopf_normal_form",Type::Record,std::move(hopf)});

        auto curve=std::make_shared<ValueSchema>();
        addFields(*curve,{"format","kind","status","message","coverage","evidence",
            "primary_parameter_name","secondary_parameter_name"},Type::String);
        addFields(*curve,{"requested","completed","rows","evaluations","iterations","resumed"},Type::Integer);
        addFields(*curve,{"primary_parameter","secondary_parameter","frequency","x","vector_real","vector_imag",
            "tangents","residuals","step_sizes","spectral_check_passed","extra_critical_modes"},Type::RealMatrix);
        auto checkpoint=std::make_shared<ValueSchema>();
        addFields(*checkpoint,{"format","signature","checksum"},Type::String);
        addFields(*checkpoint,{"version","available"},Type::Integer);
        addFields(*checkpoint,{"next_step"},Type::Real);
        addFields(*checkpoint,{"point","tangent"},Type::RealMatrix);
        curve->fields.push_back({"checkpoint",Type::Record,std::move(checkpoint)});
        schema->fields.push_back({"curve",Type::Record,std::move(curve)});
        value->schema=std::move(schema);return valid?Type::Record:Type::Invalid;
    }
