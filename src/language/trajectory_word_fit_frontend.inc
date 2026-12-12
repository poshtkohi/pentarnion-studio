    std::optional<Type> checkWordFitCall(const ExprPtr& value) {
        if (value->text != "wordfit") return {};
        const auto count = value->children.size();
        if (m_options.languageVersion != "0.2" || hasNamedArguments(value) || count < 2 || count > 3 ||
            value->children[0]->type != Type::RealMatrix || value->children[1]->type != Type::RealMatrix ||
            (count == 3 && value->children[2]->type != Type::Record)) {
            add("E2600", "Use wordfit(samples, dictionary[, options]) with two real matrices in language 0.2.", value->span);
            return Type::Invalid;
        }
        auto schema = std::make_shared<ValueSchema>();
        for (const auto* key : {"status", "method"}) schema->fields.push_back({key,Type::String,{}});
        for (const auto* key : {"coefficients", "singular_values", "column_scales", "active_columns"})
            schema->fields.push_back({key,Type::RealMatrix,{}});
        for (const auto* key : {"rank", "selected_rank", "structural_rank", "structural_rank_conflict", "training_windows",
                                "heldout_windows", "training_trajectories", "heldout_trajectories", "training_compatible",
                                "heldout_compatible"})
            schema->fields.push_back({key,Type::Integer,{}});
        for (const auto* key : {"training_rms", "training_relative_residual", "heldout_rms", "heldout_relative_residual",
                                "normalized_rcond"})
            schema->fields.push_back({key,Type::Real,{}});
        value->schema = std::move(schema);
        return Type::Record;
    }

