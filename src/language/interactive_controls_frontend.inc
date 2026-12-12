    std::optional<Type> checkInteractiveControlsCall(const ExprPtr& call) {
        const auto& name = call->text;
        const bool panel = name == "uipanel";
        const bool slider = name == "uislider";
        const bool checkbox = name == "uicheckbox";
        const bool dropdown = name == "uidropdown";
        const bool button = name == "uibutton";
        const bool handler = name == "uion";
        const bool caps = name == "uicapabilities";
        if (!panel && !slider && !checkbox && !dropdown && !button && !handler &&
            !caps && name != "uishow" && name != "uirun" && name != "uiclose")
            return {};

        bool valid = true;
        const auto require = [&](bool condition, std::string message, SourceSpan span) {
            if (!condition) {
                valid = false;
                add("E2740", std::move(message), span);
            }
        };
        require(m_options.languageVersion == "0.2" && !hasNamedArguments(call),
                "Interactive Controls commands require language 0.2 and positional arguments.", call->span);
        require(caps || (!m_blockDepth && !m_functionDepth),
                "Declare and operate Interactive Controls at script or worksheet group scope.", call->span);
        const auto n = call->children.size();
        const auto is = [&](std::size_t at, Type type) {
            return at < n && call->children[at]->type == type;
        };
        if (caps) {
            require(n == 0, "Use uicapabilities() without arguments.", call->span);
            auto schema = std::make_shared<ValueSchema>();
            for (const auto* field : {"available", "player", "inline_controls", "avi", "png", "mp4", "trajectory_movies"})
                schema->fields.push_back({field, Type::Boolean, {}});
            call->schema = std::move(schema);
            return valid ? Type::Record : Type::Invalid;
        }
        if (panel) {
            require(n == 3 && is(0, Type::String) && is(1, Type::Integer) && is(2, Type::Record),
                    "Use uipanel(key, figure_number, options(...)).", call->span);
            auto schema = std::make_shared<ValueSchema>();
            schema->fields.push_back({"key", Type::String, {}});
            call->schema = std::move(schema);
            return valid ? Type::Record : Type::Invalid;
        }
        require(is(0, Type::Record), "Supply the original panel handle returned by uipanel.", call->span);
        const auto binding = [&](std::initializer_list<Type> supported) {
            if (n < 3) return;
            const auto& slot = call->children[2];
            require(slot->kind == ExprKind::Reference && m_bindings.contains(slot->text),
                    "A control binding must be a writable workspace variable name.", slot->span);
            require(std::find(supported.begin(), supported.end(), slot->type) != supported.end(),
                    "This control cannot bind the declared variable type.", slot->span);
        };
        if (slider || checkbox || dropdown) {
            require(n == (dropdown ? 5u : 4u) && is(1, Type::String) &&
                    (dropdown ? is(3, Type::Record) && is(4, Type::Record) : is(3, Type::Record)),
                    "Use a panel, control key, writable binding, and options. A dropdown also needs its choices record.", call->span);
            if (slider) binding({Type::Integer, Type::Real});
            if (checkbox) binding({Type::Boolean});
            if (dropdown) binding({Type::Integer, Type::String});
        } else if (button) {
            require((n == 3 || n == 4) && is(1, Type::String) && is(n == 3 ? 2 : 3, Type::Record),
                    "Use uibutton(panel, key[, integer_counter], options(...)).", call->span);
            if (n == 4) binding({Type::Integer});
        } else if (handler) {
            require((n == 2 || (n == 3 && is(1, Type::String))) && is(n == 2 ? 1 : 2, Type::Function),
                    "Use uion(panel[, control_key], @named_function).", call->span);
            if (n == 2 || n == 3) {
                const auto& ref = call->children.back();
                const auto fn = ref->function;
                require(ref->kind == ExprKind::FunctionHandle && fn && fn->result == Type::Void,
                        "An interactive handler must name a checked void Studio function.", ref->span);
                if (fn) for (const auto& param : fn->parameters)
                    require(param.type == Type::Real || param.type == Type::Integer ||
                            param.type == Type::Boolean || param.type == Type::String,
                            "A handler formal must have type real, integer, boolean or string.", param.span);
            }
        } else require(n == 1, "Supply one interactive panel handle.", call->span);
        return valid ? Type::Void : Type::Invalid;
    }
