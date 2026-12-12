    std::optional<Type> checkSerializationOperation(const ExprPtr& value) {
        if (m_options.languageVersion != "0.2") return {};
        const auto member = value->children.front();
        if (member->kind != ExprKind::Member) return {};
        const auto receiver = member->children.front();
        if (receiver->kind != ExprKind::Reference || receiver->text != "serialize" ||
            m_bindings.contains("serialize")) return {};

        const auto& name = member->text;
        const auto operation = "serialize." + name;
        const auto count = value->children.size() - 1;
        bool valid = true;
        const auto require = [&](bool condition, std::string message) {
            if (!condition) {
                add("E2890", std::move(message), value->span);
                valid = false;
            }
        };
        const auto argument = [&](std::size_t index) -> const ExprPtr& { return value->children[index + 1]; };
        const auto arity = [&](std::size_t minimum, std::size_t maximum) {
            require(count >= minimum && count <= maximum, "Wrong number of arguments for " + operation + ".");
        };
        const auto checkedData = [&](std::size_t index) {
            if (index >= count) return;
            const auto type = argument(index)->type;
            require(type != Type::Void && type != Type::Function && !liveTaskType(type),
                "Serialization requires data values with a checked type.");
        };
        const auto stringInput = [&](std::size_t index) {
            if (index < count) require(argument(index)->type == Type::String,
                operation + " requires JSON text as its first argument.");
        };
        const auto pathInput = [&] {
            if (count) require(argument(0)->type == Type::Path || argument(0)->type == Type::String,
                "Use a path or string as the first argument of " + operation + ".");
        };
        const auto booleanOption = [&](std::size_t index) {
            if (index >= count || argument(index)->type == Type::Boolean) return;
            const auto literal = signedLiteral(argument(index));
            require(argument(index)->type == Type::Integer && (!literal || *literal == 0 || *literal == 1),
                "The optional flag for " + operation + " requires boolean or integer 0/1.");
        };
        const auto byteInput = [&] {
            if (!count) return;
            const auto& operand = argument(0);
            const auto fieldType = [&](std::string_view field) {
                if (!operand->schema) return Type::Invalid;
                const auto found = std::find_if(operand->schema->fields.begin(), operand->schema->fields.end(),
                    [&](const SchemaField& candidate) { return candidate.name == field; });
                return found == operand->schema->fields.end() ? Type::Invalid : found->type;
            };
            require(operand->type == Type::Record && fieldType("format") == Type::String &&
                fieldType("kind") == Type::String && fieldType("sample") == Type::Integer &&
                fieldType("size") == Type::Integer && fieldType("capacity") == Type::Integer,
                operation + " requires a byte-buffer sequence.");
        };
        require(!hasNamedArguments(value), "Use positional arguments for " + operation + ".");
        for (std::size_t index = 0; index < count; ++index) check(argument(index), true);

        Type result = Type::Void;
        if (name == "to_json" || name == "to_binary") {
            arity(1, name == "to_json" ? 2 : 1);
            checkedData(0);
            if (name == "to_json") {
                booleanOption(1);
                result = Type::String;
            } else {
                value->schema = stringOperationSequenceSchema(Type::Integer);
                result = Type::Record;
            }
        } else if (name == "from_json" || name == "from_binary" ||
                   name == "load_json" || name == "load_binary") {
            arity(2, 2);
            if (name == "from_json") stringInput(0);
            else if (name == "from_binary") byteInput();
            else pathInput();
            checkedData(1);
            if (count >= 2) {
                result = argument(1)->type;
                value->schema = argument(1)->schema;
            }
        } else if (name == "save_json" || name == "save_binary") {
            arity(2, 3);
            pathInput();
            checkedData(1);
            booleanOption(2);
        } else {
            require(false, "Unknown serialization operation: " + operation + ".");
        }
        if (!valid) return Type::Invalid;
        value->kind = ExprKind::SerializationCall;
        value->text = operation;
        value->children.erase(value->children.begin());
        value->argumentNames.clear();
        return result;
    }
