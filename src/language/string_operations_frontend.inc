    static std::shared_ptr<const ValueSchema> stringOperationSequenceSchema(
            Type sampleType, std::shared_ptr<const ValueSchema> sample = {}) {
        auto result = std::make_shared<ValueSchema>();
        result->fields = {{"format", Type::String, {}}, {"kind", Type::String, {}},
            {"sample", sampleType, std::move(sample)}, {"size", Type::Integer, {}},
            {"capacity", Type::Integer, {}}};
        return result;
    }

    static std::shared_ptr<const ValueSchema> regexRecordSchema(bool capture = false) {
        auto result = std::make_shared<ValueSchema>();
        result->fields = {{"found", Type::Boolean, {}}, {"start", Type::Integer, {}},
            {"end", Type::Integer, {}}, {"text", Type::String, {}}};
        if (capture) {
            result->fields.push_back({"name", Type::String, {}});
        } else {
            result->fields.push_back({"captures", Type::Record,
                stringOperationSequenceSchema(Type::Record, regexRecordSchema(true))});
        }
        return result;
    }

    std::optional<Type> checkStringOperation(const ExprPtr& value) {
        if (m_options.languageVersion != "0.2") return {};
        const auto member = value->children.front();
        if (member->kind != ExprKind::Member) return {};
        const auto receiver = member->children.front();
        if (receiver->kind != ExprKind::Reference ||
            (receiver->text != "text" && receiver->text != "regex") ||
            m_bindings.contains(receiver->text)) return {};

        const bool regex = receiver->text == "regex";
        const auto& name = member->text;
        const auto operation = receiver->text + "." + name;
        const std::size_t count = value->children.size() - 1;
        bool valid = true;
        const auto require = [&](bool condition, std::string message) {
            if (!condition) {
                add(regex ? "E2873" : "E2872", std::move(message), value->span);
                valid = false;
            }
        };
        const auto argument = [&](std::size_t index) -> const ExprPtr& { return value->children[index + 1]; };
        const auto arity = [&](std::size_t minimum, std::size_t maximum) {
            require(count >= minimum && count <= maximum,
                "Wrong number of arguments for " + operation + ".");
        };
        const auto expectedType = [&](std::size_t index, Type type) {
            if (index >= count) return;
            const auto actual = argument(index)->type;
            require(actual == type || (type == Type::Real && actual == Type::Integer),
                "Argument " + std::to_string(index + 1) + " of " + operation +
                " must be " + std::string(typeName(type)) + ".");
        };
        const auto sequence = [&](std::size_t index, Type itemType) {
            if (index >= count) return;
            const auto& entry = argument(index);
            const auto fieldType = [&](std::string_view field) {
                if (!entry->schema) return Type::Invalid;
                const auto found = std::find_if(entry->schema->fields.begin(), entry->schema->fields.end(),
                    [&](const SchemaField& candidate) { return candidate.name == field; });
                return found == entry->schema->fields.end() ? Type::Invalid : found->type;
            };
            require(entry->type == Type::Record && fieldType("format") == Type::String &&
                fieldType("kind") == Type::String && fieldType("sample") == itemType &&
                fieldType("size") == Type::Integer && fieldType("capacity") == Type::Integer,
                "Use a checked " + std::string(typeName(itemType)) + " sequence for " + operation + ".");
        };
        require(!hasNamedArguments(value), "Use positional arguments for " + operation + ".");
        for (std::size_t index = 0; index < count; ++index) check(argument(index), true);

        Type result = Type::String;
        if (regex) {
            if (name == "escape") {
                arity(1, 1);
                expectedType(0, Type::String);
            } else if (name == "replace") {
                arity(3, 5);
                for (std::size_t index = 0; index < 4; ++index) expectedType(index, Type::String);
                expectedType(4, Type::Integer);
            } else if (name == "find_all" || name == "split" || name == "matches" ||
                       name == "is_match" || name == "match") {
                arity(2, name == "find_all" || name == "split" ? 4 : 3);
                for (std::size_t index = 0; index < 3; ++index) expectedType(index, Type::String);
                expectedType(3, Type::Integer);
                if (name == "find_all") {
                    value->schema = stringOperationSequenceSchema(Type::Record, regexRecordSchema());
                    result = Type::Record;
                } else if (name == "split") {
                    value->schema = stringOperationSequenceSchema(Type::String);
                    result = Type::Record;
                } else if (name == "match") {
                    value->schema = regexRecordSchema();
                    result = Type::Record;
                } else {
                    result = Type::Boolean;
                }
            } else {
                require(false, "Unknown regex operation: " + name + ".");
            }
        } else if (name == "length" || name == "trim" || name == "lower" || name == "upper" ||
                   name == "casefold" || name == "to_bytes" || name == "codepoints") {
            arity(1, 1);
            expectedType(0, Type::String);
            if (name == "length") result = Type::Integer;
            if (name == "to_bytes" || name == "codepoints") {
                value->schema = stringOperationSequenceSchema(Type::Integer);
                result = Type::Record;
            }
        } else if (name == "normalize") {
            arity(1, 2);
            expectedType(0, Type::String);
            expectedType(1, Type::String);
        } else if (name == "copy" || name == "slice") {
            require(count == 3 || (name == "copy" && count == 1),
                "Use " + operation + "(s, first, last)" + (name == "copy" ? " or text.copy(s)." : "."));
            expectedType(0, Type::String);
            expectedType(1, Type::Integer);
            expectedType(2, Type::Integer);
        } else if (name == "codepoint") {
            arity(2, 2);
            expectedType(0, Type::String);
            expectedType(1, Type::Integer);
            result = Type::Integer;
        } else if (name == "from_codepoint") {
            arity(1, 1);
            expectedType(0, Type::Integer);
        } else if (name == "from_bytes" || name == "from_codepoints") {
            arity(1, 1);
            sequence(0, Type::Integer);
        } else if (name == "contains" || name == "starts_with" || name == "ends_with" ||
                   name == "find" || name == "split" || name == "replace") {
            arity(name == "replace" ? 3 : 2, name == "replace" ? 4 :
                name == "split" || name == "find" ? 3 : 2);
            expectedType(0, Type::String);
            expectedType(1, Type::String);
            if (name == "replace") {
                expectedType(2, Type::String);
                expectedType(3, Type::Integer);
            } else if (name == "find") {
                expectedType(2, Type::Integer);
                result = Type::Integer;
            } else if (name == "split") {
                expectedType(2, Type::Integer);
                value->schema = stringOperationSequenceSchema(Type::String);
                result = Type::Record;
            } else {
                result = Type::Boolean;
            }
        } else if (name == "join") {
            arity(2, 2);
            sequence(0, Type::String);
            expectedType(1, Type::String);
        } else if (name == "concat") {
            arity(1, 64);
            for (std::size_t index = 0; index < count; ++index) expectedType(index, Type::String);
        } else if (name == "parse_integer" || name == "parse_real") {
            arity(1, name == "parse_integer" ? 2 : 1);
            expectedType(0, Type::String);
            expectedType(1, Type::Integer);
            result = name == "parse_integer" ? Type::Integer : Type::Real;
        } else if (name == "format_integer") {
            arity(1, 2);
            expectedType(0, Type::Integer);
            expectedType(1, Type::Integer);
        } else if (name == "format_real") {
            arity(1, 3);
            expectedType(0, Type::Real);
            expectedType(1, Type::String);
            expectedType(2, Type::Integer);
        } else {
            require(false, "Unknown text operation: " + name + ".");
        }
        if (!valid) return Type::Invalid;
        value->kind = ExprKind::StringOperationCall;
        value->text = operation;
        value->children.erase(value->children.begin());
        value->argumentNames.clear();
        return result;
    }
