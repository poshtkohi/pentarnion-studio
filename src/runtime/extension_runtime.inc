    void runExtensionImport(const language::Statement& statement) {
        if (variables_.contains(statement.name) || variables_.size() >= options_.maxWorkspaceVariables)
            fail("R2860", "An extension namespace cannot replace an existing workspace binding.", statement.span);
        if (!statement.declaredSchema) fail("R2860", "The checked extension schema is unavailable.", statement.span);
        auto record = std::make_shared<RecordData>();
        record->extensionNamespace = true;
        for (const auto& field : statement.declaredSchema->fields) {
            tick(statement.span);
            if (!field.schema || !field.schema->function || !field.schema->function->extension)
                fail("R2860", "The checked extension export is unavailable.", statement.span);
            record->fields.emplace(field.name, FunctionValue{field.schema->function, {}, {}});
        }
        const RecordValue extension = std::move(record);
        checkFoundationWorkspace(statement.name, extension, statement.span);
        variables_.emplace(statement.name, extension);
        // Archives retain provenance and manifests, but they do not contain external executables.
        researchCapture_.historyComplete = false;
        lastValue_.reset();
        lastName_.clear();
    }

    native_extensions::Value extensionInput(const Value& argument, const language::OdeVariable& parameter,
                                            const native_extensions::Port& port, SourceSpan span) {
        using native_extensions::Kind;
        const auto value = convert(argument, parameter.type, span, parameter.schema);
        native_extensions::Value output{port.type.kind, 1, 1, {}};
        if (port.type.kind == Kind::Real) {
            output.values.push_back(finite(real(value, span), span));
            return output;
        }
        const auto appendElement = [&](const P& element) {
            if (element.context().gamma() != context_.gamma())
                fail("R2860", "Extension input carries a different Pentarnion gamma.", span);
            output.values.insert(output.values.end(), element.coefficients().begin(), element.coefficients().end());
        };
        if (port.type.kind == Kind::Pentarnion) {
            appendElement(std::get<P>(value));
            return output;
        }
        const auto& matrix = *std::get<MatrixValue>(value);
        const bool pentarnion = port.type.kind == Kind::PentarnionMatrix;
        const std::size_t width = pentarnion ? 5 : 1;
        if (matrix.pentarnion != pentarnion || !matrix.rows || !matrix.columns ||
            matrix.columns > 1048576 / width || matrix.rows > 1048576 / width / matrix.columns ||
            matrix.rows * matrix.columns != matrix.values.size() ||
            (port.type.rows && (matrix.rows != port.type.rows || matrix.columns != port.type.columns)))
            fail("R2860", "Extension input '" + port.name + "' does not match its array shape or coordinate limits.", span);
        output.rows = matrix.rows;
        output.columns = matrix.columns;
        output.values.reserve(matrix.values.size() * width);
        for (std::size_t column = 0; column < matrix.columns; ++column)
            for (std::size_t row = 0; row < matrix.rows; ++row) {
                tick(span);
                const auto& entry = matrix.values[row * matrix.columns + column];
                if (pentarnion) appendElement(entry);
                else output.values.push_back(finite(entry.coefficients()[0], span));
            }
        return output;
    }

    Value extensionOutput(const native_extensions::Value& encoded, const native_extensions::Port& port,
                          SourceSpan span) {
        using native_extensions::Kind;
        const bool pentarnion = encoded.kind == Kind::Pentarnion || encoded.kind == Kind::PentarnionMatrix;
        const std::uint64_t width = pentarnion ? 5 : 1;
        if (encoded.kind != port.type.kind || !encoded.rows || !encoded.columns ||
            encoded.columns > 1048576 / width || encoded.rows > 1048576 / width / encoded.columns ||
            encoded.values.size() != encoded.rows * encoded.columns * width ||
            (port.type.rows && (encoded.rows != port.type.rows || encoded.columns != port.type.columns)))
            fail("R2860", "Extension output '" + port.name + "' does not match its checked type and shape.", span);
        const auto entry = [&](std::size_t linear) {
            algebra::Coefficients coefficients{};
            const auto offset = static_cast<std::size_t>(width) * linear;
            for (std::size_t k = 0; k < width; ++k) coefficients[k] = finite(encoded.values[offset + k], span);
            return P(context_, coefficients);
        };
        if (encoded.kind == Kind::Real) return finite(encoded.values.front(), span);
        if (encoded.kind == Kind::Pentarnion) return entry(0);
        auto matrix = newMatrix(static_cast<std::size_t>(encoded.rows), static_cast<std::size_t>(encoded.columns), pentarnion, span);
        if (port.type.rows) matrix->fixedShape = {matrix->rows, matrix->columns};
        matrix->values.reserve(static_cast<std::size_t>(encoded.rows * encoded.columns));
        for (std::size_t row = 0; row < matrix->rows; ++row)
            for (std::size_t column = 0; column < matrix->columns; ++column) {
                tick(span);
                matrix->values.push_back(entry(column * matrix->rows + row));
            }
        return MatrixValue(std::move(matrix));
    }

    void recordExtensionCall(const native_extensions::Manifest& manifest, const native_extensions::Export& entry,
                             const std::string& binaryHash, const std::vector<Value>& inputs, const Value& output,
                             SourceSpan span) noexcept {
        try {
            if (researchCapture_.calls.size() >= detail::ResearchCapture::maximumCalls ||
                researchCapture_.callBytes >= detail::ResearchCapture::maximumCallBytes - 4096) {
                researchCapture_.callsComplete = false;
                return;
            }
            using Json = nlohmann::json;
            auto remaining = std::min<std::size_t>(2 * 1024 * 1024,
                detail::ResearchCapture::maximumCallBytes - researchCapture_.callBytes);
            auto arguments = Json::array();
            for (const auto& input : inputs) arguments.push_back(researchValueSnapshot(input, span, remaining));
            Json event{{"family", "native_extension"}, {"package_id", manifest.id}, {"release", manifest.release},
                {"export", entry.name}, {"binary_sha256", binaryHash},
                {"manifest_sha256", ode::detail::sha256(*manifest.source)}, {"algebra", manifest.algebra},
                {"gamma", context_.gamma()}, {"source_hash", result_.sourceHash}, {"offset", span.offset},
                {"arguments", std::move(arguments)}, {"result", researchValueSnapshot(output, span, remaining)}};
            const auto bytes = event.dump().size();
            if (bytes > detail::ResearchCapture::maximumCallBytes - researchCapture_.callBytes) {
                researchCapture_.callsComplete = false;
                return;
            }
            researchCapture_.calls.push_back(std::move(event));
            researchCapture_.callBytes += bytes;
        } catch (...) {
            researchCapture_.callsComplete = false;
        }
    }

    Value callExtension(const language::FunctionDefinition& function, const std::vector<Value>& arguments, SourceSpan span) {
        if (options_.uiRestoringWorksheet) rejectWorksheetControlSetup(span);
        if (taskNesting_ != 0 || tasks::currentTaskId() || tasks::holdsGuard())
            fail("R2860", "Call Studio Native Extensions in the owning script or worksheet, outside parallel workers.", span);
        const auto& binding = *function.extension;
        if (!binding.manifest || binding.index > binding.manifest->exports.size())
            fail("R2860", "The checked extension binding is unavailable.", span);
        const auto& manifest = *binding.manifest;
        if (result_.analysis.program.algebraId != manifest.algebra || context_.gamma() < manifest.minimumGamma ||
            context_.gamma() > manifest.maximumGamma)
            fail("R2860", "The extension does not support the current algebra and gamma.", span);
        try {
            const auto library = native_extensions::resolveLibrary(manifest);
            if (binding.index == manifest.exports.size()) {
                const auto hash = ode::detail::fileHash(library);
                if (!manifest.sha256.empty() && manifest.sha256 != hash)
                    fail("R2860", "The extension library does not match its manifest SHA-256.", span);
                std::map<std::string, Value> roles;
                for (const auto& entry : manifest.exports) roles.emplace(entry.name, entry.role);
                return makeRecord({{"package_id", manifest.id}, {"release", manifest.release}, {"algebra", manifest.algebra},
                    {"binary_sha256", hash}, {"manifest_sha256", ode::detail::sha256(*manifest.source)},
                    {"gamma", context_.gamma()}, {"gamma_minimum", manifest.minimumGamma},
                    {"gamma_maximum", manifest.maximumGamma}, {"export_count", static_cast<I>(manifest.exports.size())},
                    {"roles", makeRecord(std::move(roles), span)}}, span);
            }

            const auto& entry = manifest.exports[binding.index];
            native_extensions::Invocation invocation;
            invocation.library = library;
            invocation.packageId = manifest.id;
            invocation.packageVersion = manifest.release;
            invocation.exportName = entry.name;
            invocation.sha256 = manifest.sha256;
            invocation.gamma = context_.gamma();
            invocation.timeoutMs = manifest.timeoutMs;
            std::size_t inputCoordinates = 0;
            constexpr std::size_t maximumInputCoordinates = 4 * 1024 * 1024;
            for (std::size_t n = 0; n < entry.parameters.size(); ++n) {
                auto input = extensionInput(arguments[n], function.parameters[n], entry.parameters[n], span);
                if (input.values.size() > maximumInputCoordinates - inputCoordinates)
                    fail("R2860", "The aggregate extension input exceeds the coordinate budget.", span);
                inputCoordinates += input.values.size();
                invocation.inputs.push_back(std::move(input));
            }
            for (const auto& port : entry.returns) invocation.outputs.push_back(port.type);
            const auto result = native_extensions::invoke(invocation, options_.cancellation);
            if (result.outputs.size() != entry.returns.size()) fail("R2860", "Incorrect extension output count.", span);

            Value output;
            if (entry.returns.size() == 1) output = extensionOutput(result.outputs.front(), entry.returns.front(), span);
            else {
                std::map<std::string, Value> fields;
                for (std::size_t n = 0; n < entry.returns.size(); ++n)
                    fields.emplace(entry.returns[n].name, extensionOutput(result.outputs[n], entry.returns[n], span));
                output = makeRecord(std::move(fields), span);
            }
            recordExtensionCall(manifest, entry, result.sha256, arguments, output, span);
            return output;
        } catch (const native_extensions::ExtensionError& error) {
            fail(error.cancelled() ? "R1006" : "R2860", "Extension " + manifest.id + "." + function.name + ": " + error.what(), span);
        } catch (const Failure&) {
            throw;
        } catch (const std::exception& error) {
            fail("R2860", "Extension " + manifest.id + "." + function.name + ": " + error.what(), span);
        }
    }
