    static std::shared_ptr<const ValueSchema> taskResourceSchema(std::string_view name, const SchemaField* payload = nullptr) {
        auto descriptor = std::make_shared<ValueSchema>();
        descriptor->taskResource = name;
        if (payload) descriptor->elements.push_back(*payload);
        return descriptor;
    }

    bool sameTaskResource(const std::shared_ptr<const ValueSchema>& expected,
                          const std::shared_ptr<const ValueSchema>& actual) const {
        return expected && actual && expected->taskResource == actual->taskResource &&
            (expected->elements.empty() || sameTaskPayload(expected, actual));
    }

    bool parallelArgumentMatches(const OdeVariable& parameter, Type type,
                                 const std::shared_ptr<const ValueSchema>& schema) const {
        if (!typeAssignable(type, parameter.type)) return false;
        if (parameter.type == Type::TaskResource) return sameTaskResource(parameter.schema, schema);
        if (taskHandleType(parameter.type)) return sameTaskPayload(parameter.schema, schema);
        return (parameter.type == Type::Element && scalarType(type)) || compatibleSchema(parameter.schema, schema);
    }

    static bool containsScopedResource(Type type, const std::shared_ptr<const ValueSchema>& schema) {
        if (!schema) return false;
        if (type == Type::TaskResource && (schema->taskResource == "guard" || schema->taskResource == "stream")) return true;
        const auto scoped = [](const SchemaField& field) { return containsScopedResource(field.type, field.schema); };
        return std::any_of(schema->fields.begin(), schema->fields.end(), scoped) ||
            std::any_of(schema->elements.begin(), schema->elements.end(), scoped);
    }

    static bool containsLiveTaskType(Type type, const std::shared_ptr<const ValueSchema>& schema) {
        if (liveTaskType(type)) return true;
        if (!schema) return false;
        const auto live = [](const SchemaField& field) { return containsLiveTaskType(field.type, field.schema); };
        return std::any_of(schema->fields.begin(), schema->fields.end(), live) ||
            std::any_of(schema->elements.begin(), schema->elements.end(), live);
    }

    bool taskGuardInScope() const {
        return std::any_of(m_bindings.begin(), m_bindings.end(), [](const auto& item) {
            const auto& binding = item.second;
            return binding.type == Type::TaskResource && binding.schema && binding.schema->taskResource == "guard";
        });
    }

    std::optional<Type> checkTaskSyncCall(const ExprPtr& value) {
        if (m_options.languageVersion != "0.2") return {};
        const auto& name = value->text;
        const auto& arguments = value->children;
        const auto count = arguments.size();
        const bool positional = !hasNamedArguments(value);
        const auto reject = [&](std::string message) {
            add("E2712", std::move(message), value->span);
            return Type::Invalid;
        };
        const auto kind = [&](std::size_t index, std::string_view resource) {
            return index < count && arguments[index]->type == Type::TaskResource && arguments[index]->schema &&
                arguments[index]->schema->taskResource == resource;
        };
        const auto integer = [&](std::size_t index) {
            return index < count && arguments[index]->type == Type::Integer;
        };
        const auto options = [&](std::size_t index) {
            return index >= count || checkParallelOptions(arguments[index], ParallelOptions::Wait);
        };
        const auto payload = [&](std::size_t index) {
            return index < count ? taskPayload(arguments[index]) : nullptr;
        };
        const auto matchingValue = [&](const SchemaField* expected, std::size_t index) {
            if (!expected || index >= count) return false;
            const auto& argument = arguments[index];
            if (containsLiveTaskType(argument->type, argument->schema)) return false;
            return expected->type == argument->type && compatibleSchema(expected->schema, argument->schema);
        };
        const auto resourceResult = [&](const SchemaField* item = nullptr) {
            value->schema = taskResourceSchema(name, item);
            return Type::TaskResource;
        };
        const auto emptyRecord = [] { return std::make_shared<ValueSchema>(); };

        if (name == "mutex" || name == "event") {
            if (!positional || count != 0) return reject("Use " + name + "() without arguments.");
            return resourceResult();
        }
        if (name == "condition") {
            if (!positional || count != 1 || !kind(0, "mutex")) return reject("Use condition(mutex).");
            return resourceResult();
        }
        if (name == "semaphore" || name == "team") {
            if (!positional || count != 1 || !integer(0)) return reject("Use " + name + "(integer_capacity).");
            return resourceResult();
        }
        if (name == "atomic") {
            if (!positional || (count != 1 && count != 2) || !integer(0))
                return reject("Use atomic(integer_initial_value[,options(boolean=1)]).");
            if (count == 2) {
                const auto& configuration = arguments[1];
                if (configuration->type != Type::Record || !configuration->schema ||
                    configuration->schema->fields.size()!=1 || configuration->schema->fields.front().name!="boolean" ||
                    configuration->schema->fields.front().type != Type::Integer)
                    return reject("Atomic Boolean mode uses options(boolean=1) with initial value 0 or 1.");
            }
            const SchemaField item{{}, Type::Integer, {}};
            return resourceResult(&item);
        }
        if (name == "shared" || name == "channel") {
            const bool shared = name == "shared";
            if (!positional || count < 2 || count > (shared ? 2u : 3u) || (shared ? !kind(0, "mutex") : !integer(0)))
                return reject(shared ? "Use shared(mutex, initial_value)." : "Use channel(integer_capacity, prototype[,options(...)]) .");
            const auto& item = arguments[1];
            if (item->type == Type::Void || item->type == Type::Invalid || containsLiveTaskType(item->type, item->schema))
                return reject("Shared values and channel messages must be ordinary typed data.");
            if (count == 3) {
                if (arguments[2]->type != Type::Record) return reject("Channel limits use an options(...) record.");
                if (arguments[2]->schema && std::any_of(arguments[2]->schema->fields.begin(), arguments[2]->schema->fields.end(),
                    [](const auto& field) { return field.name != "bytes" || field.type != Type::Integer; }))
                    return reject("Use options(bytes=integer_limit) for channel storage bounds.");
            }
            const SchemaField field{{}, item->type, item->schema};
            return resourceResult(&field);
        }
        if (name == "shared_get" || name == "shared_set") {
            const bool write = name == "shared_set";
            const auto* field = payload(0);
            if (!positional || count != (write ? 3u : 2u) || !kind(0, "shared") || !kind(1, "guard") ||
                !field || (write && !matchingValue(field, 2)))
                return reject(write ? "Use shared_set(typed_shared, guard, matching_value)." : "Use shared_get(typed_shared, guard).");
            if (write) return Type::Integer;
            value->schema = field->schema;
            return field->type;
        }
        if (name == "with_lock" || name == "with_permit" || name == "team_run") {
            const bool team = name == "team_run";
            const bool lock = name == "with_lock";
            if (taskGuardInScope()) return reject("A scoped wait cannot begin while a mutex guard is held.");
            if (!positional || count < 2 || !kind(0, team ? "team" : lock ? "mutex" : "semaphore") ||
                arguments[1]->type != Type::Function || !arguments[1]->schema || !arguments[1]->schema->function)
                return reject("Use " + name + " with the corresponding resource and a typed function handle.");
            const auto& function = *arguments[1]->schema->function;
            if (lock && (function.parameters.empty() || !parallelArgumentMatches(function.parameters[0], Type::TaskResource, taskResourceSchema("guard"))))
                return reject("The first with_lock callback parameter must have type guard.");
            if (team) {
                if (function.parameters.size() != 1 || function.parameters[0].type != Type::Integer || count > 3)
                    return reject("A team_run callback accepts one Integer rank.");
                if (count == 3 && !checkParallelOptions(arguments[2], ParallelOptions::Map)) return Type::Invalid;
                value->schema = taskPayload(function.result, function.resultSchema);
                return Type::TaskBatch;
            }
            const auto prefix = lock ? 1u : 0u;
            if (function.parameters.size() != count - 2 + prefix) return reject("The scoped callback argument count differs from its signature.");
            for (std::size_t index = 2; index < count; ++index) {
                const auto& argument = arguments[index];
                if (!parallelArgumentMatches(function.parameters[index - 2 + prefix], argument->type, argument->schema))
                    return reject("The scoped callback argument type or schema differs from its signature.");
            }
            if (containsScopedResource(function.result, function.resultSchema)) return reject("A scoped callback cannot return a live guard.");
            value->schema = function.resultSchema;
            return function.result;
        }
        if (name == "condition_wait") {
            if (!positional || count < 2 || count > 3 || !kind(0, "condition") || !kind(1, "guard") || !options(2))
                return reject("Use condition_wait(condition, guard[,options(timeout=...)]).");
            return Type::String;
        }
        if (name == "condition_notify") {
            if (!positional || (count != 1 && (count != 2 || !integer(1))) || !kind(0, "condition"))
                return reject("Use condition_notify(condition[,all]).");
            return Type::Void;
        }
        if (name == "send" || name == "try_send" || name == "receive" || name == "try_receive") {
            const bool read = name == "receive" || name == "try_receive";
            const bool timed = name == "send" || name == "receive";
            if (timed && taskGuardInScope()) return reject("Release the mutex guard before sending or receiving with a blocking channel call.");
            const auto base = read ? 1u : 2u;
            const auto* field = payload(0);
            if (!positional || count < base || count > base + (timed ? 1u : 0u) || !kind(0, "channel") || !field ||
                (!read && !matchingValue(field, 1)) || !options(base))
                return reject("Use " + name + " with a typed channel and a matching message for sends.");
            if (!read) return Type::String;
            auto schema = emptyRecord();
            schema->fields = {{"state", Type::String, {}}, {"value", field->type, field->schema}, {"obtained", Type::Integer, {}}};
            value->schema = std::move(schema);
            return Type::Record;
        }
        if (name == "close_channel" || name == "channel_info") {
            if (!positional || count != 1 || !kind(0, "channel")) return reject("Use " + name + "(channel).");
            if (name == "close_channel") return Type::Integer;
            auto schema = emptyRecord();
            for (const auto field : {"size", "capacity", "bytes", "byte_limit", "closed"}) schema->fields.push_back({field, Type::Integer, {}});
            value->schema = std::move(schema);
            return Type::Record;
        }
        if (name == "atomic_load" || name == "atomic_store" || name == "atomic_exchange" ||
            name == "atomic_fetch_add" || name == "atomic_fetch_sub" || name == "atomic_compare_exchange") {
            const bool compare = name == "atomic_compare_exchange";
            const auto required = compare ? 3u : name == "atomic_load" ? 1u : 2u;
            if (!positional || count != required || !kind(0, "atomic") || (required >= 2 && !integer(1)) || (compare && !integer(2)))
                return reject("Use " + name + " with an atomic integer and integer operands.");
            if (compare) {
                auto schema = emptyRecord();
                schema->fields = {{"observed", Type::Integer, {}}, {"exchanged", Type::Integer, {}}};
                value->schema = std::move(schema);
                return Type::Record;
            }
            return Type::Integer;
        }
        if (name == "event_set" || name == "event_reset" || name == "event_wait" || name == "barrier") {
            const bool suspend = name == "barrier" || name == "event_wait";
            if (suspend && taskGuardInScope()) return reject("Release the mutex guard before waiting for an event or team barrier.");
            if (!positional || (count != 1 && (!suspend || count != 2)) ||
                !kind(0, name == "barrier" ? "team" : "event") || !options(1))
                return reject("Use " + name + " with its corresponding resource and optional wait options.");
            return suspend ? Type::String : Type::Integer;
        }
        return {};
    }
