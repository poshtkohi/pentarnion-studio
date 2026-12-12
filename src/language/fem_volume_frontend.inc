    std::optional<Type> checkFemVolumeCall(const ExprPtr& value) {
        const bool certified=value->text=="femsolve3_certified";
        const bool mixed=value->text=="femsolve3_darcy";
        if(!certified&&!mixed&&value->text!="femsolve3")return {};
        const auto count=value->children.size();
        const auto invalid=[&](const char* message){add("E2215",message,value->span);return Type::Invalid;};
        const auto usage=certified?
            "Use femsolve3_certified(vertices,tetrahedra,options(equilibrated_flux=...,tolerance=...)) in language 0.2.":
            mixed?"Use femsolve3_darcy(vertices,tetrahedra,@source[,options]) in language 0.2.":
            "Use femsolve3(subdivisions,@forcing[,options]) or femsolve3(vertices,tetrahedra,@forcing[,options]) in language 0.2.";
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value)||count<2||count>4)
            return invalid(usage);
        const auto first=value->children[0]->type;
        const auto second=value->children[1]->type;
        const bool tetrahedral=second==Type::RealMatrix;
        if(certified) {
            if(!tetrahedral||first!=Type::RealMatrix||count!=3||value->children[2]->type!=Type::Record)
                return invalid(usage);
        } else if(tetrahedral) {
            if(first!=Type::RealMatrix||count<3||value->children[2]->type!=Type::Function||
               (count==4&&value->children[3]->type!=Type::Record))
                return invalid(usage);
        } else if(mixed||(first!=Type::Integer&&first!=Type::RealMatrix)||second!=Type::Function||
                  count>3||(count==3&&value->children[2]->type!=Type::Record))
            return invalid(usage);
        auto schema=std::make_shared<ValueSchema>();
        for(const auto* field:{"dof_coordinates","dof_values","mesh_vertices"})
            schema->fields.push_back({field,Type::RealMatrix,{}});
        if(tetrahedral) {
            for(const auto* field:{"tetrahedra","boundary_faces"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            schema->fields.push_back({"boundary_elements",Type::Integer,{}});
            schema->fields.push_back({"adaptive_history",Type::RealMatrix,{}});
            schema->fields.push_back({certified?"cell_energy_bounds":"cell_indicators",Type::RealMatrix,{}});
            schema->fields.push_back({"refinement_cycles",Type::Integer,{}});
            schema->fields.push_back({certified?"has_certified_bound":"has_adaptive_indicator",Type::Integer,{}});
            schema->fields.push_back({"adaptive_status",Type::String,{}});
            schema->fields.push_back({certified?"certified_energy_bound":"adaptive_indicator",Type::Real,{}});
        } else schema->fields.push_back({"hexahedra",Type::RealMatrix,{}});
        for(const auto* field:{"spatial_dimension","order","dofs","elements","essential_dofs","converged","has_exact",
             "iterations","field_evaluations","native_work","estimated_bytes"})
            schema->fields.push_back({field,Type::Integer,{}});
        for(const auto* field:{"residual_norm","relative_residual","l2_error","max_cell_width"})
            schema->fields.push_back({field,Type::Real,{}});
        for(const auto* field:{"format","backend","forcing_cache_key"})
            schema->fields.push_back({field,Type::String,{}});
        if(mixed) {
            for(const auto* field:{"pressure","flux_coefficients","cell_balance","face_vertices","face_flux"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            schema->fields.push_back({"discretization",Type::String,{}});
        }
        if(certified) {
            schema->fields.push_back({"field_representation",Type::String,{}});
            schema->fields.push_back({"diffusion_model",Type::String,{}});
            schema->fields.push_back({"reaction_model",Type::String,{}});
            schema->fields.push_back({"reaction_affine",Type::RealMatrix,{}});
            schema->fields.push_back({"robin",Type::RealMatrix,{}});
            schema->fields.push_back({"flux_space",Type::String,{}});
            schema->fields.push_back({"rt0_coefficients",Type::RealMatrix,{}});
            schema->fields.push_back({"flux_representation",Type::String,{}});
            schema->fields.push_back({"forcing_polynomial_verified",Type::Integer,{}});
            schema->fields.push_back({"neumann_gauge",Type::String,{}});
            schema->fields.push_back({"diffusion_affine",Type::RealMatrix,{}});
            schema->fields.push_back({"diffusion_quadratic",Type::RealMatrix,{}});
            schema->fields.push_back({"dirichlet_lift",Type::RealMatrix,{}});
            schema->fields.push_back({"correction_dof_values",Type::RealMatrix,{}});
        }
        value->schema=std::move(schema);
        return Type::Record;
    }
