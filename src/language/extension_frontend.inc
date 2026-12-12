    static Type extensionPortType(native_extensions::Kind kind) {
        using native_extensions::Kind;
        switch (kind) {
        case Kind::Real: return Type::Real;
        case Kind::Pentarnion: return Type::Pentarnion;
        case Kind::RealMatrix: return Type::RealMatrix;
        case Kind::PentarnionMatrix: return Type::PentarnionMatrix;
        }
        return Type::Invalid;
    }

    static std::shared_ptr<const ValueSchema> extensionPortSchema(const native_extensions::Port& port) {
        const auto type = extensionPortType(port.type.kind);
        if ((type != Type::RealMatrix && type != Type::PentarnionMatrix) || !port.type.rows)
            return {};
        auto schema = std::make_shared<ValueSchema>();
        schema->shape = {static_cast<std::size_t>(port.type.rows), static_cast<std::size_t>(port.type.columns)};
        return schema;
    }

    std::shared_ptr<const FunctionDefinition> extensionFunction(
        std::shared_ptr<const native_extensions::Manifest> manifest, std::size_t index,
        SourceSpan span) {
        auto function = std::make_shared<FunctionDefinition>();
        function->span = span;
        function->origin = sourceOrigin();
        function->extension = std::make_shared<native_extensions::ExportBinding>(
            native_extensions::ExportBinding{manifest, index});
        if (index == manifest->exports.size()) {
            function->name = "info";
            function->result = Type::Record;
            auto result = std::make_shared<ValueSchema>();
            for (const auto* field : {"package_id", "release", "algebra", "binary_sha256", "manifest_sha256"})
                result->fields.push_back({field, Type::String, {}});
            for (const auto* field : {"gamma", "gamma_minimum", "gamma_maximum"})
                result->fields.push_back({field, Type::Real, {}});
            result->fields.push_back({"export_count", Type::Integer, {}});
            auto roles = std::make_shared<ValueSchema>();
            for (const auto& entry : manifest->exports)
                roles->fields.push_back({entry.name, Type::String, {}});
            result->fields.push_back({"roles", Type::Record, std::move(roles)});
            function->resultSchema = std::move(result);
            return function;
        }
        const auto& entry = manifest->exports[index];
        function->name = entry.name;
        for (const auto& port : entry.parameters) {
            const auto schema = extensionPortSchema(port);
            function->parameters.push_back({port.name, extensionPortType(port.type.kind), span, schema});
            function->parameterSchemas.push_back(schema);
        }
        if (entry.returns.size() == 1) {
            function->result = extensionPortType(entry.returns.front().type.kind);
            function->resultSchema = extensionPortSchema(entry.returns.front());
        } else {
            function->result = Type::Record;
            auto result = std::make_shared<ValueSchema>();
            for (const auto& port : entry.returns)
                result->fields.push_back({port.name, extensionPortType(port.type.kind), extensionPortSchema(port)});
            function->resultSchema = std::move(result);
        }
        return function;
    }

    Statement extensionImport(const Token& beginning) {
        const auto path = advance();
        if (path.kind != TokenKind::String) syntax("E2860", "An extension import requires a quoted .pnx.json path.", path.span);
        expect("as");
        const auto alias = name();
        Statement statement;
        statement.kind = StatementKind::Import;
        statement.name = text(alias);
        statement.nameSpan = alias.span;
        statement.span = terminate(beginning.span, alias.span);
        if (m_blockDepth || m_functionDepth || protectedName(alias) || m_bindings.contains(statement.name)) {
            add("E2860", "An extension needs a new namespace at file or Command Window scope.", alias.span);
            return statement;
        }
        try {
            native_extensions::ManifestSnapshot snapshot;
            if (m_options.moduleResolver) {
                snapshot = [&](const std::filesystem::path& canonical) -> std::optional<std::string> {
                    const auto utf8 = canonical.generic_u8string();
                    const std::string identity(utf8.begin(), utf8.end());
                    auto source = m_options.moduleResolver(identity, m_options.sourceDirectory);
                    if (!source || source->identity != identity) return {};
                    return std::move(source->source);
                };
            }
            auto manifest = std::make_shared<native_extensions::Manifest>(
                native_extensions::readManifest(m_options.sourceDirectory, decoded(text(path)), snapshot));
            if (manifest->algebra != m_result.program.algebraId || m_result.program.gamma < manifest->minimumGamma ||
                m_result.program.gamma > manifest->maximumGamma)
                throw std::runtime_error("The extension does not support the current algebra and gamma.");
            const auto bytes = manifest->source->size();
            if (bytes > m_options.maximumImportBytes - std::min(m_importBudget->bytes, m_options.maximumImportBytes))
                throw std::runtime_error("Aggregate imported manifests and source exceed the import budget.");
            const auto pathBytes = manifest->manifestFile.generic_u8string();
            std::string id(pathBytes.begin(), pathBytes.end());
            if (!m_importedIdentities.insert(id).second)
                throw std::runtime_error("This extension is already imported in the source. Reuse its namespace.");
            m_importBudget->bytes += bytes;

            auto schema = std::make_shared<ValueSchema>();
            schema->extensionNamespace = true;
            for (std::size_t index = 0; index <= manifest->exports.size(); ++index) {
                auto function = extensionFunction(manifest, index, statement.span);
                schema->fields.push_back({function->name, Type::Function, callableSchema(std::move(function))});
            }
            m_bindings.emplace(statement.name, Binding{Type::Record, alias.span, {}, {}, schema});
            m_result.symbols.push_back({statement.name, Type::Record, alias.span, {}, {}, schema});
            m_result.dependencies.push_back({std::move(id), manifest->source});
            statement.extensionManifest = std::move(manifest);
            statement.declaredSchema = std::move(schema);
        } catch (const std::exception& error) {
            add("E2860", std::string("Cannot check extension import: ") + error.what(), path.span);
        }
        return statement;
    }
