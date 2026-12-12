    std::optional<Type> checkPdeFluxCall(const ExprPtr& value) {
        if (value->text != "pdeflux") return {};
        bool valid = true;
        const auto require = [&](bool condition, std::string message) {
            if (!condition) {
                add("E2112", std::move(message), value->span);
                valid = false;
            }
        };
        require(m_options.languageVersion == "0.2", "pdeflux requires language 0.2.");
        const bool planar = value->children.size() == 5;
        require((planar || value->children.size() == 4) && !hasNamedArguments(value),
            "Use pdeflux(native_flux, faces, initial_fields, options) or pdeflux(native_flux, x_faces, y_faces, initial_fields, options).");
        if (!valid) return Type::Invalid;
        const auto& callable = value->children[0];
        const auto function = callable->function ? callable->function : callable->schema ? callable->schema->function : nullptr;
        require(callable->type == Type::Function && bool(function), "pdeflux requires a checked native function signature.");
        if (!function) return Type::Invalid;
        const auto signature = pdeFluxSignature(*function, planar);
        require(signature.error.empty(), signature.error);
        if (!valid) return Type::Invalid;
        for (std::size_t axis = 1; axis <= (planar ? 2u : 1u); ++axis) {
            const auto grid = value->children[axis]->type;
            require(grid == Type::RealMatrix || rangeType(grid), "Each periodic grid axis requires a vector of real cell faces.");
        }
        const auto& initial = value->children[planar ? 3 : 2];
        const auto matches = [&](Type type, const std::shared_ptr<const ValueSchema>& schema, const OdeVariable& field) {
            if (field.type == Type::Real) return type == Type::RealMatrix || (!planar && rangeType(type));
            if (field.type == Type::Pentarnion) return type == Type::PentarnionMatrix;
            return type == Type::ElementMatrix && schema && schema->algebra && schema->algebra->hash() == field.schema->algebra->hash();
        };
        if (initial->type == Type::Record || initial->type == Type::Tuple) {
            if (initial->schema) {
                const auto named = initial->type == Type::Record;
                const auto& entries = named ? initial->schema->fields : initial->schema->elements;
                require(entries.size() == signature.fields.size(), "Supply one initial array for each conserved field.");
                if (entries.size() == signature.fields.size()) {
                    for (std::size_t index = 0; index < signature.fields.size(); ++index) {
                        const auto& field = signature.fields[index];
                        const auto entry = named ? std::ranges::find(entries, field.name, &SchemaField::name)
                                                 : entries.begin() + static_cast<std::ptrdiff_t>(index);
                        require(entry != entries.end() && matches(entry->type, entry->schema, field),
                            "Initial array for " + field.name + " must match the conserved field type and algebra.");
                    }
                }
            }
        } else {
            require(signature.fields.size() == 1 && matches(initial->type, initial->schema, signature.fields.front()),
                "A single initial array must match the sole conserved field's type and algebra.");
        }
        const auto& settings = value->children.back();
        require(settings->type == Type::Record, "pdeflux settings must be an options record.");
        if (settings->schema) {
            const auto& fields = settings->schema->fields;
            const auto times = std::ranges::find(fields, "times", &SchemaField::name);
            const auto speed = std::ranges::find(fields, "speed", &SchemaField::name);
            require(times != fields.end() && (times->type == Type::RealMatrix || rangeType(times->type)),
                "Set times to a real vector of increasing sample times.");
            require(speed != fields.end() && scalarType(speed->type), "Set speed to a nonnegative real characteristic-speed bound.");
        }
        auto schema = std::make_shared<ValueSchema>();
        for (const auto* key : {"format", "method", "integrator", "boundary", "status"})
            schema->fields.push_back({key, Type::String, {}});
        for (const auto* key : {"x", "t"}) schema->fields.push_back({key, Type::RealMatrix, {}});
        if (planar) {
            for (const auto* key : {"y", "x_faces", "y_faces"}) schema->fields.push_back({key, Type::RealMatrix, {}});
            for (const auto* key : {"nx", "ny"}) schema->fields.push_back({key, Type::Integer, {}});
            schema->fields.push_back({"dy", Type::Real, {}});
        } else {
            schema->fields.push_back({"faces", Type::RealMatrix, {}});
        }
        for (const auto* key : {"nodes", "dimension", "steps", "flux_evaluations", "native_work", "order"})
            schema->fields.push_back({key, Type::Integer, {}});
        for (const auto* key : {"dx", "min_dt", "max_dt", "max_cfl", "speed"}) schema->fields.push_back({key, Type::Real, {}});
        auto fieldSchema = std::make_shared<ValueSchema>();
        for (const auto* key : {"coefficients", "initial_integral", "initial_integral_absolute", "conservation_drift"})
            fieldSchema->fields.push_back({key, Type::RealMatrix, {}});
        for (const auto* key : {"algebra_id", "algebra_hash", "basis_labels", "value_layout"})
            fieldSchema->fields.push_back({key, Type::String, {}});
        fieldSchema->fields.push_back({"components", Type::Integer, {}});
        fieldSchema->fields.push_back({"gamma", Type::Real, {}});
        auto fields = std::make_shared<ValueSchema>();
        for (const auto& field : signature.fields) fields->fields.push_back({field.name, Type::Record, fieldSchema});
        schema->fields.push_back({"fields", Type::Record, fields});
        value->schema = std::move(schema);
        return valid ? Type::Record : Type::Invalid;
    }
