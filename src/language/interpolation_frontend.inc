    std::optional<Type> checkInterpolationCall(const ExprPtr& value) {
        const auto& name = value->text;
        const bool one = name == "interp1";
        const bool two = name == "interp2";
        const bool three = name == "interp3";
        const bool general = name == "interpnd";
        const bool scattered = name == "scatteredinterp";
        if (!one && !two && !three && !general && !scattered) return {};
        if (m_options.languageVersion != "0.2") {
            add("E1601", "Interpolation requires language 0.2.", value->span);
            return Type::Invalid;
        }

        const std::size_t count = value->children.size();
        const std::size_t base = two ? 5 : three ? 7 : 3;
        const std::size_t sampleIndex = two ? 2 : three ? 3 : 1;
        const bool options = scattered && count > base && value->children.back()->type == Type::Record;
        const std::size_t positional = count - static_cast<std::size_t>(options);
        if (positional < base || positional > base + 2 || hasNamedArguments(value)) {
            add("E1205", "Use the required interpolation inputs followed by optional method and boundary strings.", value->span);
            return Type::Invalid;
        }
        bool valid = true;
        auto require = [&](bool condition, const std::string& message, SourceSpan span) {
            if (!condition) {
                add("E1204", message, span);
                valid = false;
            }
        };
        auto isRealArray = [](Type type) {
            return scalarType(type) || rangeType(type) || type == Type::RealMatrix ||
                type == Type::LogicalMatrix || type == Type::RealSeries || type == Type::Invalid;
        };
        if (general) {
            const auto& axes = value->children[0];
            require(axes->type == Type::Tuple, "interpnd requires a tuple of ordered real coordinate vectors.", axes->span);
            if (axes->schema) {
                require(axes->schema->elements.size() >= 2, "interpnd requires at least two coordinate axes.", axes->span);
                for (const auto& axis : axes->schema->elements)
                    require(isRealArray(axis.type), "Each interpnd axis must contain real coordinates.", axes->span);
            }
        } else {
            for (std::size_t i = 0; i < sampleIndex; ++i) {
                const auto& axis = value->children[i];
                require(isRealArray(axis->type), "Interpolation coordinates must be real.", axis->span);
            }
        }
        bool scalarResult = !general && !scattered;
        std::vector<std::size_t> resultShape;
        for (std::size_t i = sampleIndex + 1; i < base; ++i) {
            const auto& query = value->children[i];
            require(isRealArray(query->type), "Interpolation queries must contain real coordinates.", query->span);
            scalarResult = scalarResult && scalarType(query->type);
            if (!scalarType(query->type) && resultShape.empty())
                resultShape = universalExpressionShape(query);
        }
        if ((general || scattered) && resultShape.size() == 2) resultShape[1] = 1;
        for (std::size_t i = base; i < positional; ++i)
            require(value->children[i]->type == Type::String, "Interpolation method and boundary policy must be strings.", value->children[i]->span);

        if (options) {
            const auto& settings = value->children.back();
            if (settings->schema) for (const auto& field : settings->schema->fields) {
                require(field.name == "power" || field.name == "smoothing" || field.name == "shape",
                    "Unknown scattered interpolation option: " + field.name, settings->span);
                require(scalarType(field.type), "Scattered interpolation options must be real scalars.", settings->span);
            }
        }

        const auto& sample = value->children[sampleIndex];
        auto definition = sample->schema ? sample->schema->algebra : algebra::universal::DefinitionPtr{};
        Type entryType = sample->type;
        if (entryType == Type::Tensor) {
            entryType = sample->schema ? sample->schema->tensorEntryType : Type::Invalid;
        } else if (entryType == Type::ElementSeries) {
            entryType = sample->schema && sample->schema->seriesElementType == Type::Complex ? Type::Complex : Type::Element;
        } else if (entryType == Type::ElementMatrix) {
            entryType = Type::Element;
        } else if (entryType == Type::PentarnionMatrix || entryType == Type::PentarnionSeries) {
            entryType = Type::Pentarnion;
        } else if (isRealArray(entryType)) {
            entryType = Type::Real;
        }
        if (entryType == Type::Element) {
            require(static_cast<bool>(definition), "Interpolation samples require a resolved immutable algebra.", sample->span);
            if (definition) {
                auto schema = std::make_shared<ValueSchema>();
                schema->algebra = definition;
                schema->shape = resultShape;
                value->schema = schema;
            }
            return valid ? (scalarResult ? Type::Element : Type::ElementMatrix) : Type::Invalid;
        }
        if (entryType == Type::Complex) {
            if (!scalarResult) {
                auto schema = std::make_shared<ValueSchema>();
                schema->algebra = algebra::universal::builtin("complex");
                schema->shape = resultShape;
                value->schema = schema;
            }
            return valid ? (scalarResult ? Type::Complex : Type::ElementMatrix) : Type::Invalid;
        }
        if (!scalarResult && !resultShape.empty())
            value->schema = universalArraySchema({}, resultShape);
        if (entryType == Type::Pentarnion)
            return valid ? (scalarResult ? Type::Pentarnion : Type::PentarnionMatrix) : Type::Invalid;
        require(entryType == Type::Real, "Interpolation samples must contain real, complex or algebra values.", sample->span);
        return valid ? (scalarResult ? Type::Real : Type::RealMatrix) : Type::Invalid;
    }

