    std::string portableFlux(const Expr& value) {
        if (!options_.allowScientificAdapters)
            unsupported("Conservative PDE export requires explicit --scientific-adapters opt-in.", value.span);
        if (value.children.size() != 4)
            unsupported("Portable pdeflux supports one spatial dimension with a uniform periodic grid.", value.span);

        const auto& callback = *value.children[0];
        const auto definition = resolvedFunction(callback);
        if (!definition || !definition->captureNames.empty() || callback.text != definition->name ||
            (callback.kind != ExprKind::Reference && callback.kind != ExprKind::FunctionHandle &&
             callback.kind != ExprKind::Member))
            unsupported("Portable pdeflux requires a direct handle to a closed native flux function.", callback.span);
        const auto signature = pdeFluxSignature(*definition);
        if (!signature.error.empty()) unsupported(signature.error, callback.span);

        const auto& settings = *value.children[3];
        if (!settings.schema) unsupported("Portable pdeflux requires a checked options record.", settings.span);
        const auto settingSpan = [&](std::string_view name) {
            const auto found = std::find(settings.argumentNames.begin(), settings.argumentNames.end(), name);
            const auto index = static_cast<std::size_t>(found - settings.argumentNames.begin());
            return index < settings.children.size() ? settings.children[index]->span : settings.span;
        };
        static const std::set<std::string> supportedSettings{
            "times", "speed", "order", "cfl", "max_steps", "max_seconds", "parameters"};
        const std::vector<SchemaField> noBindings;
        const auto* bindings = &noBindings;
        for (const auto& entry : settings.schema->fields) {
            if (!supportedSettings.contains(entry.name))
                unsupported("No portable pdeflux mapping for option " + entry.name + ".", settingSpan(entry.name));
            if (entry.name == "parameters") {
                if (entry.type != Type::Record || !entry.schema)
                    unsupported("Portable pdeflux parameters require a checked record of fixed scalar bindings.",
                        settingSpan(entry.name));
                bindings = &entry.schema->fields;
            }
        }
        for (const auto* required : {"times", "speed"}) {
            if (std::ranges::find(settings.schema->fields, required, &SchemaField::name) == settings.schema->fields.end())
                unsupported(std::string("Portable pdeflux requires ") + required + ".", settings.span);
        }
        const auto& initial = *value.children[2];
        if ((initial.type == Type::Record || initial.type == Type::Tuple) && !initial.schema)
            unsupported("Portable pdeflux initial fields require a checked record or tuple.", initial.span);

        std::vector<std::string> names, widths, constructors, metadata, parameterNames, defaults;
        for (const auto& field : signature.fields) {
            names.push_back(q(field.name));
            widths.push_back(std::to_string(coordinateWidth(field.type, field.schema)));
            constructors.push_back(odeConstructor(field));
            std::string id = "real_coordinates", hash, basis = "1", gamma = "0";
            if (field.type == Type::Pentarnion) {
                id = "A_gamma_v1";
                basis = "1,i,j,k,ell";
                gamma = python() ? "p_runtime.GAMMA" : helper("gamma", {});
            } else if (field.type == Type::Element) {
                const auto& algebra = *field.schema->algebra;
                id = algebra.id();
                hash = algebra.hash();
                basis.clear();
                for (const auto& label : algebra.basis()) {
                    if (!basis.empty()) basis += ',';
                    basis += label;
                }
            }
            metadata.push_back(list({q(id), q(hash), q(basis), gamma}, true));
        }

        const auto firstParameter = 3 + signature.fields.size();
        std::set<std::string> usedBindings;
        for (auto index = firstParameter; index < definition->parameters.size(); ++index) {
            const auto& parameter = definition->parameters[index];
            const auto binding = std::ranges::find(*bindings, parameter.name, &SchemaField::name);
            const auto schema = index < definition->parameterSchemas.size()
                ? definition->parameterSchemas[index] : parameter.schema;
            if (parameter.type != Type::Real && parameter.type != Type::Integer &&
                parameter.type != Type::Pentarnion && parameter.type != Type::Element)
                unsupported("Portable pdeflux supports real, integer, Pentarnion and checked algebra fixed parameters.",
                    parameter.span);
            parameterNames.push_back(q(parameter.name));
            if (binding != bindings->end()) {
                const auto typeMatches = binding->type == parameter.type ||
                    (parameter.type == Type::Real && binding->type == Type::Integer);
                const auto algebraMatches = parameter.type != Type::Element ||
                    (schema && schema->algebra && binding->schema && binding->schema->algebra &&
                     schema->algebra->hash() == binding->schema->algebra->hash());
                if (!typeMatches || !algebraMatches)
                    unsupported("Portable pdeflux binding must preserve the fixed parameter type for " + parameter.name + ".",
                        settingSpan("parameters"));
                usedBindings.insert(parameter.name);
                defaults.push_back(python() ? "None" : "[]");
            } else if (index < definition->parameterDefaults.size() && definition->parameterDefaults[index]) {
                const auto& fallback = definition->parameterDefaults[index];
                defaults.push_back(cast(expression(fallback), parameter.type, schema, fallback->span));
            } else {
                unsupported("Missing portable pdeflux binding for " + parameter.name + ".", settings.span);
            }
        }
        if (usedBindings.size() != bindings->size())
            unsupported("Portable pdeflux binds only trailing fixed callback parameters.", settingSpan("parameters"));

        portableFlux_ = true;
        const auto handle = (python() ? "" : "@") + functionName(definition, callback.span);
        return "penta_flux(" + handle + "," + expression(value.children[1]) + "," + expression(value.children[2]) +
            "," + expression(value.children[3]) + "," + list(names, true) + "," + list(widths) + "," +
            list(constructors, true) + "," + list(metadata, true) + "," + list(parameterNames, true) + "," +
            list(defaults, true) + ")";
    }
