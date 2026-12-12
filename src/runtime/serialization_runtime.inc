    static bool serializationHasIo(std::string_view operation) {
        return operation.starts_with("serialize.save_") || operation.starts_with("serialize.load_");
    }

    std::vector<std::uint8_t> serializationInputBytes(const Value& value, SourceSpan span) {
        const auto sequence = dsReadSequence(value, span);
        if (sequence.kind != "bytes")
            fail("R2890", "serialize.from_binary requires a byte buffer.", span);
        std::vector<std::uint8_t> bytes;
        bytes.reserve(static_cast<std::size_t>(sequence.size));
        for (I index = 0; index < sequence.size; ++index) {
            tick(span);
            const auto cell = dsSequenceCell(sequence, index, span);
            const auto* byte = std::get_if<I>(&cell);
            if (!byte || *byte < 0 || *byte > 255)
                fail("R2890", "Binary input contains an invalid byte.", span);
            bytes.push_back(static_cast<std::uint8_t>(*byte));
        }
        return bytes;
    }

    Value evaluateSerialization(const Expr& expression, std::size_t depth) {
        namespace transport = serialization_io;
        const auto span = expression.span;
        const auto& operation = expression.text;
        if (serializationHasIo(operation)) {
            if (options_.uiRestoringWorksheet) rejectWorksheetControlSetup(span);
            if (taskNesting_ || tasks::currentTaskId())
                fail("R2702", "Run serialization file operations in the owning script, worksheet, or Command Window.", span);
        }

        std::vector<Value> arguments;
        arguments.reserve(expression.children.size());
        for (const auto& child : expression.children) arguments.push_back(evaluate(*child, depth + 1));
        const auto flag = [&](std::size_t index) {
            if (index >= arguments.size()) return false;
            if (const auto* boolean = std::get_if<BooleanValue>(&arguments[index])) return boolean->value;
            if (const auto* integer = std::get_if<I>(&arguments[index]); integer && (*integer == 0 || *integer == 1))
                return *integer == 1;
            fail("R2890", "A serialization option requires boolean or integer 0/1.", span);
        };
        const auto path = [&] { return filesystemPath(arguments.at(0), span); };
        const auto decode = [&](const nlohmann::json& payload) {
            return decodeSerializableValue(payload, arguments.at(1), expression.schema, span);
        };

        transport::Context context;
        context.files.base = options_.dataDirectory;
        context.files.checkpoint = [&] { tick(span); };
        try {
            if (operation == "serialize.to_json")
                return transport::toJson(context, encodeSerializableValue(arguments.at(0), span), flag(1));
            if (operation == "serialize.from_json")
                return decode(transport::fromJson(context, std::get<std::string>(arguments.at(0))));
            if (operation == "serialize.to_binary") {
                context.maxBytes = static_cast<std::size_t>(DsLimit);
                const auto bytes = transport::toBinary(context, encodeSerializableValue(arguments.at(0), span));
                std::vector<Value> cells;
                cells.reserve(bytes.size());
                for (const auto byte : bytes) cells.emplace_back(static_cast<I>(byte));
                return dsNewSequence("bytes", I(0), DsLimit, cells, span);
            }
            if (operation == "serialize.from_binary") {
                context.maxBytes = static_cast<std::size_t>(DsLimit);
                return decode(transport::fromBinary(context, serializationInputBytes(arguments.at(0), span)));
            }
            if (operation == "serialize.save_json") {
                transport::saveJson(context, path(), encodeSerializableValue(arguments.at(1), span), flag(2));
                return I(0);
            }
            if (operation == "serialize.save_binary") {
                transport::saveBinary(context, path(), encodeSerializableValue(arguments.at(1), span), flag(2));
                return I(0);
            }
            if (operation == "serialize.load_json") return decode(transport::loadJson(context, path()));
            if (operation == "serialize.load_binary") return decode(transport::loadBinary(context, path()));
            fail("R2890", "Unknown checked serialization operation.", span);
        } catch (const transport::Error& error) {
            fail("R2890", operation + ": " + error.what(), span);
        } catch (const filesystem_ops::Error& error) {
            fail("R2890", operation + ": " + error.what(), span);
        } catch (const nlohmann::json::exception&) {
            fail("R2890", operation + ": invalid serialized value encoding.", span);
        }
    }
