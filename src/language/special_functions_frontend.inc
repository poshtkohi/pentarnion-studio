    // New special-function names are contextual. Existing scripts may use
    // names such as gamma for variables or user functions.
    std::optional<Type> checkSpecialFunctionCall(const ExprPtr& value) {
        const auto& name = value->text;
        const auto parameters = algebra::special_math::parameterCount(name);
        if (!parameters || m_bindings.contains(name)) return {};
        const bool legacyErrorFunction = name == "erf" || name == "erfc";
        const std::size_t argumentIndex = algebra::special_math::argumentFirst(name) ? 0 : *parameters;
        if (legacyErrorFunction && value->children.size() == 1) {
            const auto& operand = value->children.front();
            const auto type = operand->type;
            if (scalarType(type) || type == Type::Complex || type == Type::RealMatrix ||
                type == Type::LogicalMatrix || rangeType(type)) return {};
            if ((type == Type::Element || type == Type::ElementMatrix) &&
                operand->schema && operand->schema->algebra) {
                const auto& kind = operand->schema->algebra->builtinKind();
                if (kind == "real" || kind == "complex") return {};
            }
        }
        bool valid = true;
        auto require = [&](bool okay, const std::string& message, SourceSpan span) {
            if (!okay) {
                add("E1204", message, span);
                valid = false;
            }
        };
        if (m_options.languageVersion != "0.2") {
            add("E1601", "Special functions require language 0.2.", value->span);
            return Type::Invalid;
        }
        if (hasNamedArguments(value) || value->children.size() != *parameters + 1) {
            add("E1205", name + " requires one argument and " + std::to_string(*parameters) +
                " positional real parameter(s); Jacobi functions use (u,m).", value->span);
            return Type::Invalid;
        }
        for (std::size_t i = 0; i < value->children.size(); ++i) {
            if (i == argumentIndex) continue;
            const auto& parameter = value->children[i];
            require(scalarType(parameter->type), "Special-function parameters must be real scalars.",
                parameter->span);
            if (scalarType(parameter->type)) warnWiden(parameter, Type::Real);
        }
        const auto& operand = value->children[argumentIndex];
        Type type = operand->type;
        if (scalarType(type)) {
            warnWiden(operand, Type::Real);
            type = Type::Real;
        } else if (rangeType(type) || type == Type::LogicalMatrix) {
            type = Type::RealMatrix;
        } else if (type == Type::Element || type == Type::ElementMatrix) {
            const auto definition = universalDefinition(operand);
            require(definition && !definition->unit().empty(),
                "An algebra-valued special function requires a validated algebra unit.",
                operand->span);
            if (definition) {
                const auto& power = definition->properties().powerAssociative;
                const auto& associativity = definition->properties().associative;
                const bool proved = (power.value && power.evidence == algebra::universal::Evidence::ProvedExact) ||
                    (associativity.value && associativity.evidence == algebra::universal::Evidence::ProvedExact);
                require(proved,
                    "An algebra-valued special function requires exactly proved power associativity.",
                    operand->span);
            }
            value->schema = operand->schema;
        } else if (type == Type::PentarnionMatrix || type == Type::RealMatrix) {
            value->schema = operand->schema;
        } else if (type != Type::Pentarnion && type != Type::Complex) {
            require(false, "A special-function argument must be real, complex, an algebra element, or a numeric array.",
                operand->span);
        }
        return valid ? type : Type::Invalid;
    }
