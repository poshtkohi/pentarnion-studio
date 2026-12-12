    std::optional<Type> checkCandidateExportCall(const ExprPtr& value) {
        const auto& name = value->text;
        if (!candidateExportBuiltin(name)) return {};

        const bool directory = name == "newcandidaterun";
        const auto& args = value->children;
        bool valid = m_options.languageVersion == "0.2" && !hasNamedArguments(value) &&
            (directory ? args.size() == 1 : (args.size() >= 5 && args.size() <= 7));
        if (valid) {
            valid = directory ? args[0]->type == Type::String :
                args[0]->type == Type::OdeModel && args[1]->type == Type::Record &&
                args[2]->type == Type::Integer && args[3]->type == Type::Integer &&
                args[4]->type == Type::String && (args.size() == 5 || args[5]->type == Type::String) &&
                (args.size() < 7 || args[6]->type == Type::Record);
        }
        if (!valid) {
            add("E2054", "Use newcandidaterun(relative_folder) or "
                "exportodecandidate(model,evidence,evidence_row,candidate_id,run_folder"
                "[, \"flat\"[, options(width=...,height=...,trajectory_samples=...)]]).", value->span);
        }
        return valid ? Type::String : Type::Invalid;
    }
