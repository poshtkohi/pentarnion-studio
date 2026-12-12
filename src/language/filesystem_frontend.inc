    std::optional<Type> checkFilesystemCall(const ExprPtr& value) {
        if (m_options.languageVersion != "0.2") return {};
        const auto member = value->children.front();
        if (member->kind != ExprKind::Member) return {};
        const auto receiver = member->children.front();
        const bool namespaceCall = receiver->kind == ExprKind::Reference &&
            receiver->text == "fs" && !m_bindings.contains("fs");
        if (!namespaceCall) {
            if (receiver->kind == ExprKind::Reference) {
                const auto binding = m_bindings.find(receiver->text);
                if (binding == m_bindings.end() || binding->second.type != Type::Path) return {};
            }
            if (check(receiver, true) != Type::Path) return {};
        }

        const auto& name = member->text;
        const std::size_t count = value->children.size() - 1;
        const std::string operation = (namespaceCall ? "fs." : "path.") + name;
        bool valid = true;
        const auto require = [&](bool condition, std::string message) {
            if (!condition) {
                add("E2871", std::move(message), value->span);
                valid = false;
            }
        };
        const auto arity = [&](std::size_t minimum, std::size_t maximum) {
            require(count >= minimum && count <= maximum,
                    "Wrong number of arguments for " + operation + ".");
        };
        const auto argument = [&](std::size_t index) -> const ExprPtr& { return value->children[index + 1]; };
        const auto argType = [&](std::size_t index) {
            return index < count ? argument(index)->type : Type::Invalid;
        };
        const auto checkType = [&](std::size_t index, Type expected) {
            if (index < count) require(argType(index) == expected,
                "Argument " + std::to_string(index + 1) + " of " + operation +
                " must be " + std::string(typeName(expected)) + ".");
        };
        const auto checkPath = [&](std::size_t index) {
            if (index < count) require(argType(index) == Type::Path || argType(index) == Type::String,
                "Argument " + std::to_string(index + 1) + " of " + operation + " must be a path or string.");
        };
        const auto checkFlag = [&](std::size_t index) {
            if (index >= count || argType(index) == Type::Boolean) return;
            const auto literal = signedLiteral(argument(index));
            require(argType(index) == Type::Integer && (!literal || *literal == 0 || *literal == 1),
                    "An optional flag for " + operation + " requires boolean or integer 0/1.");
        };
        const auto byteSequence = [&](std::size_t index) {
            if (index >= count) return;
            const auto& schema = argument(index)->schema;
            bool matched = false;
            if (argType(index) == Type::Record && schema) {
                const auto fieldType = [&](std::string_view field) {
                    const auto found = std::find_if(schema->fields.begin(), schema->fields.end(),
                        [&](const SchemaField& item) { return item.name == field; });
                    return found == schema->fields.end() ? Type::Invalid : found->type;
                };
                matched = fieldType("format") == Type::String && fieldType("kind") == Type::String &&
                    fieldType("sample") == Type::Integer && fieldType("size") == Type::Integer &&
                    fieldType("capacity") == Type::Integer;
            }
            require(matched, operation + " requires a byte-buffer sequence.");
        };
        const auto sequenceSchema = [&](Type sample) {
            auto schema = std::make_shared<ValueSchema>();
            schema->fields = {{"format", Type::String, {}}, {"kind", Type::String, {}},
                {"sample", sample, {}}, {"size", Type::Integer, {}}, {"capacity", Type::Integer, {}}};
            value->schema = std::move(schema);
        };

        require(!hasNamedArguments(value), "Use positional arguments for " + operation + ".");
        for (std::size_t index = 0; index < count; ++index) check(argument(index), true);
        Type result = Type::Void;
        if (!namespaceCall) {
            if (name == "join") {
                arity(1, 32);
                for (std::size_t index = 0; index < count; ++index) checkPath(index);
                result = Type::Path;
            } else {
                arity(0, 0);
                if (name == "parent") result = Type::Path;
                else if (name == "is_absolute") result = Type::Boolean;
                else if (name == "text" || name == "name" || name == "stem" || name == "extension")
                    result = Type::String;
                else require(false, "Unknown path method: " + name + ".");
            }
        } else if (name == "project_root") {
            arity(0, 0);
            result = Type::Path;
        } else if (name == "path") {
            arity(1, 1);
            checkType(0, Type::String);
            result = Type::Path;
        } else if (name == "absolute" || name == "canonical") {
            arity(1, 1);
            checkPath(0);
            result = Type::Path;
        } else if (name == "exists" || name == "is_file" || name == "is_directory") {
            arity(1, 1);
            checkPath(0);
            result = Type::Boolean;
        } else if (name == "stat") {
            arity(1, 1);
            checkPath(0);
            auto schema = std::make_shared<ValueSchema>();
            schema->fields = {{"kind", Type::String, {}}, {"size", Type::Integer, {}},
                {"modified_unix_seconds", Type::Integer, {}}};
            value->schema = std::move(schema);
            result = Type::Record;
        } else if (name == "list") {
            arity(1, 2);
            checkPath(0);
            checkFlag(1);
            sequenceSchema(Type::Path);
            result = Type::Record;
        } else if (name == "create_directory" || name == "remove") {
            arity(1, 2);
            checkPath(0);
            checkFlag(1);
        } else if (name == "read_text") {
            arity(1, 1);
            checkPath(0);
            result = Type::String;
        } else if (name == "read_bytes") {
            require(count == 1 || count == 3, "Use fs.read_bytes(path) or fs.read_bytes(path, offset, count).");
            checkPath(0);
            checkType(1, Type::Integer);
            checkType(2, Type::Integer);
            sequenceSchema(Type::Integer);
            result = Type::Record;
        } else if (name == "write_text" || name == "append_text") {
            arity(2, name == "write_text" ? 3 : 2);
            checkPath(0);
            checkType(1, Type::String);
            checkFlag(2);
        } else if (name == "write_bytes" || name == "append_bytes") {
            arity(2, name == "write_bytes" ? 3 : 2);
            checkPath(0);
            byteSequence(1);
            checkFlag(2);
        } else if (name == "copy" || name == "move") {
            arity(2, name == "copy" ? 4 : 3);
            checkPath(0);
            checkPath(1);
            checkFlag(2);
            checkFlag(3);
        } else {
            require(false, "Unknown filesystem operation: " + operation + ".");
        }
        if (!valid) return Type::Invalid;
        value->kind = ExprKind::FilesystemCall;
        value->text = operation;
        if (namespaceCall) value->children.erase(value->children.begin());
        else value->children.front() = receiver;
        value->argumentNames.clear();
        return result;
    }
