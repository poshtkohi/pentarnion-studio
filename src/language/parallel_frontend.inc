    enum class ParallelOptions { Wait, Loop, Map, Continuation, Reduction, Scan, Limits, Stream };

    static std::shared_ptr<const ValueSchema> taskPayload(Type type, std::shared_ptr<const ValueSchema> schema) {
        auto descriptor = std::make_shared<ValueSchema>();
        descriptor->elements.push_back({{}, type, std::move(schema)});
        return descriptor;
    }

    static const SchemaField* taskPayload(const ExprPtr& expression) {
        return expression->schema && expression->schema->elements.size() == 1
            ? &expression->schema->elements.front() : nullptr;
    }

    Statement taskHandleDeclaration() {
        const auto beginning = current();
        const auto type = declaredTypeName();
        const auto expected = m_lastDeclaredSchema;
        const auto identifier = name();
        const std::string spelling(text(identifier));
        const bool invalidName = protectedName(identifier) || m_bindings.contains(spelling);
        if (invalidName) add("E1203", "A task handle requires a new unprotected name.", identifier.span);
        expect("=");
        auto value = expression();
        const auto actual = check(value, true);
        const bool compatible = type == Type::TaskResource
            ? sameTaskResource(expected, value->schema) : taskPayload(value) && sameTaskPayload(expected, value->schema);
        if (actual != Type::Invalid && (actual != type || !compatible))
            add("E2712", "The initializer must return the specified task handle and payload type.", value->span);
        if (containsScopedResource(actual, value->schema) && !(value->kind==ExprKind::Call&&value->text=="parmap_async"))
            add("E2712", "A task-bound guard cannot be copied into another binding.", value->span);
        if (!invalidName) {
            m_bindings.emplace(spelling, Binding{type, identifier.span, {}, {}, value->schema});
            m_result.symbols.push_back({spelling, type, identifier.span, {}, {}, value->schema});
        }
        Statement result;
        result.kind = StatementKind::Declaration;
        result.name = spelling;
        result.nameSpan = identifier.span;
        result.declaredType = type;
        result.declaredSchema = value->schema;
        result.expression = std::move(value);
        result.span = terminate(beginning.span, result.expression->span);
        return result;
    }

    bool sameTaskPayload(const std::shared_ptr<const ValueSchema>& expected,
                         const std::shared_ptr<const ValueSchema>& actual) const {
        if (!expected) return true;
        if (!actual || expected->elements.size() != 1 || actual->elements.size() != 1) return false;
        const auto& target = expected->elements.front();
        const auto& value = actual->elements.front();
        return target.type == value.type && (taskHandleType(target.type)
            ? sameTaskPayload(target.schema, value.schema) : compatibleSchema(target.schema, value.schema));
    }

    Statement taskGroupStatement() {
        const auto beginning = expect("taskgroup");
        if (taskGuardInScope()) add("E2711", "Release the mutex guard before entering taskgroup.", beginning.span);
        Statement result;
        result.kind = StatementKind::TaskGroup;
        result.body = block();
        result.span = cover(beginning.span, m_tokens[m_index - 1].span);
        match(";");
        return result;
    }

    bool checkParallelOptions(const ExprPtr& value, ParallelOptions operation) {
        if (value->type == Type::Invalid) return false;
        if (value->type != Type::Record) {
            add("E2712", "Parallel options must be an options(...) record.", value->span);
            return false;
        }
        if (!value->schema) return true;
        bool valid = true;
        for (const auto& field : value->schema->fields) {
            const auto& key = field.name;
            const bool groupOptions = operation == ParallelOptions::Map || operation == ParallelOptions::Loop || operation == ParallelOptions::Stream;
            Type required = Type::Invalid;
            if (key == "timeout") required = Type::Real;
            if (groupOptions && (key == "workers" || key == "grain" || key == "seed")) required = Type::Integer;
            if (groupOptions && (key == "schedule" || key == "error")) required = Type::String;
            if ((operation == ParallelOptions::Map || operation == ParallelOptions::Stream) && key == "axis") required = Type::String;
            if (operation == ParallelOptions::Stream && (key == "queue" || key == "checkpoint_every" || key == "ordered")) required = Type::Integer;
            if (operation == ParallelOptions::Stream && key == "checkpoint") required = Type::String;
            if (operation == ParallelOptions::Loop && key == "collapse") required = Type::Integer;
            if (operation == ParallelOptions::Continuation && key == "name") required = Type::String;
            if ((operation == ParallelOptions::Reduction || operation == ParallelOptions::Scan) && key == "mode") required = Type::String;
            if (operation == ParallelOptions::Scan && (key == "associative" || key == "grain" || key=="workers")) required = Type::Integer;
            if (operation == ParallelOptions::Reduction && key == "reorder") required = Type::Integer;
            if (operation == ParallelOptions::Limits &&
                (key == "rows" || key == "solves" || key == "operations" || key == "admissions"))
                required = Type::Integer;
            if (required == Type::Invalid || !typeAssignable(field.type, required)) {
                add("E2712", "Unknown or incorrectly typed parallel option: " + key + ".", value->span);
                valid = false;
            }
        }
        return valid;
    }

    // Inspect only expressions whose value is provable at the call. Named records may
    // be reassigned, so defer their axis value to entry-time validation when it exists.
    static const Expr* collectionAxisLiteral(const Expr& options) {
        if (options.kind == ExprKind::Group) return collectionAxisLiteral(*options.children.front());
        if (options.kind != ExprKind::Call || (options.text != "options" && options.text != "with_options"))
            return nullptr;
        for (std::size_t n = 0; n < options.argumentNames.size(); ++n) {
            if (options.argumentNames[n] != "axis") continue;
            auto axis = options.children[n].get();
            while (axis->kind == ExprKind::Group) axis = axis->children.front().get();
            return axis->kind == ExprKind::StringLiteral ? axis : nullptr;
        }
        return options.text == "with_options" && !options.children.empty()
            ? collectionAxisLiteral(*options.children.front()) : nullptr;
    }

    bool checkParallelCollectionAxis(const ExprPtr& operation, const ExprPtr& input,
                                     const ExprPtr& options, const OdeVariable& parameter) {
        const auto dimensions = universalExpressionShape(input);
        const bool dense = dimensions.size() == 2 && dimensions[0] > 1 && dimensions[1] > 1;
        const auto matches = [&](bool rows) {
            Type itemType = Type::Invalid;
            std::shared_ptr<const ValueSchema> itemSchema;
            switch (input->type) {
            case Type::IntegerRange: case Type::LogicalMatrix: if (!rows) itemType = Type::Integer; break;
            case Type::RealRange: if (!rows) itemType = Type::Real; break;
            case Type::RealMatrix: itemType = rows ? Type::RealMatrix : Type::Real; break;
            case Type::PentarnionMatrix: itemType = rows ? Type::PentarnionMatrix : Type::Pentarnion; break;
            case Type::Tensor:
                if (!rows && input->schema) {
                    itemType = input->schema->tensorEntryType;
                    if(itemType==Type::Element)itemSchema=universalArraySchema(input->schema,{});
                }
                break;
            case Type::ElementMatrix:
                itemType = rows ? Type::ElementMatrix : Type::Element;
                itemSchema = universalArraySchema(input->schema, {});
                break;
            default: break;
            }
            if (rows && dimensions.size() == 2)
                itemSchema = universalArraySchema(input->schema, {1, dimensions[1]});
            return itemType != Type::Invalid && (rows || !dense || input->type==Type::Tensor) &&
                parallelArgumentMatches(parameter, itemType, itemSchema);
        };

        const auto* literal = options ? collectionAxisLiteral(*options) : nullptr;
        const bool mayHaveAxis = options && (!options->schema ||
            std::any_of(options->schema->fields.begin(), options->schema->fields.end(),
                [](const auto& field) { return field.name == "axis"; }));
        const auto location = literal ? literal->span : options ? options->span : input->span;
        if (literal && literal->text != "vector" && literal->text != "rows") {
            add("E2712", "Choose axis=\"vector\" or axis=\"rows\".", location);
            return false;
        }
        const unsigned permitted = literal ? (literal->text == "rows" ? 2u : 1u)
                                           : (mayHaveAxis ? 3u : 1u);
        const unsigned compatible = (matches(false) ? 1u : 0u) | (matches(true) ? 2u : 0u);
        operation->taskCollectionAxes = permitted & compatible;
        if (operation->taskCollectionAxes) return true;
        if (permitted == 2 && (input->type == Type::IntegerRange || input->type == Type::RealRange))
            add("E2712", "The rows axis requires matrix input. Use axis=\"vector\" for a range.", location);
        else if (permitted == 1 && dense)
            add("E2712", "The vector axis requires a row or column vector. Use axis=\"rows\" for a dense matrix.", location);
        else add("E2712", "The selected axis must produce items matching the callback type and shape. "
            "Choose axis=\"vector\" for scalar items or axis=\"rows\" for 1-by-N matrices.", location);
        return false;
    }

    static bool prohibitedIndependentCall(std::string_view name) {
        return name == "spawn" || name == "background" || name == "await" || name == "await_all" || name == "await_any" || name == "task_then" ||
            name == "send" || name == "receive" || name == "condition_wait" ||
            name == "with_permit" || name == "event_wait" || name == "barrier" || name == "team_run" || name == "parmap_async" || name == "parreceive" || name == "parclose";
    }

    void checkParallelLoop(Statement& loop) {
        std::map<std::string,std::size_t> outputs;
        const auto options=loop.arguments.empty()?nullptr:loop.arguments.front()->schema;
        const bool collapsed=options&&std::any_of(options->fields.begin(),options->fields.end(),
            [](const auto& field) {return field.name=="collapse";});
        if(!loop.arguments.empty()) {
            const auto& chosen=*loop.arguments.front();
            if(chosen.kind==ExprKind::Call && chosen.text=="options") {
                for(std::size_t n=0;n<chosen.argumentNames.size();++n) {
                    if(chosen.argumentNames[n]=="error"&&
                        chosen.children[n]->kind==ExprKind::StringLiteral&&chosen.children[n]->text=="collect")
                        add("E2711","parfor requires complete outputs. Use parmap with error=\"collect\" for partial results.",chosen.children[n]->span);
                }
            }
        }
        Statement* inner=nullptr;
        if(collapsed) {
            if(loop.body.size()!=1||loop.body.front().kind!=StatementKind::For||
               !loop.expression||loop.expression->type!=Type::IntegerRange||
               !loop.body.front().expression||loop.body.front().expression->type!=Type::IntegerRange) {
                add("E2711","collapse=2 needs a single nested for loop and two independent integer ranges.",loop.span);
                return;
            }
            inner=&loop.body.front();
            loop.text="collapsed";
            const auto referencesOuter=[&](const auto& self,const ExprPtr& expr)->bool {
                if(expr->kind==ExprKind::Reference&&expr->text==loop.name)return true;
                if(expr->function&&std::find(expr->function->captureNames.begin(),expr->function->captureNames.end(),
                    loop.name)!=expr->function->captureNames.end())return true;
                return std::any_of(expr->children.begin(),expr->children.end(),[&](const auto& child){
                    return self(self,child);
                });
            };
            if(inner->name==loop.name||referencesOuter(referencesOuter,inner->expression)) {
                add("E2711","The collapsed inner iterator and its bounds must be independent of the outer iterator.",inner->span);
                return;
            }
        }
        const auto loopIterator=[&](const std::string& name) {return name==loop.name||(inner&&inner->name==name);};
        std::vector<std::pair<std::string, SourceSpan>> reads;
        const auto mutation = [&](const std::string& name, SourceSpan span) {
            add("E2711", "parfor cannot write captured variable '" + name +
                "'. Use a local value, an indexed output out(" + loop.name + "), or an explicit reduction.", span);
        };
        using Locals = std::unordered_set<std::string>;
        std::function<void(const ExprPtr&, const Locals&, bool)> checkExpression = [&](const ExprPtr& value, const Locals& locals, bool checkEffects) {
            if (!value) return;
            if (value->kind == ExprKind::Reference && !locals.contains(value->text)) reads.emplace_back(value->text, value->span);
            if (checkEffects && value->taskBuiltin && prohibitedIndependentCall(value->text))
                add("E2711", "Blocking task communication belongs in taskgroup, outside parfor.", value->span);
            for (const auto& item : value->children) checkExpression(item, locals, checkEffects);
            if (value->kind == ExprKind::Lambda && value->function) {
                auto lambdaLocals = locals;
                for (const auto& parameter : value->function->parameters) lambdaLocals.insert(parameter.name);
                for (const auto& item : value->function->body) checkExpression(item.expression, lambdaLocals, checkEffects);
            }
        };
        std::function<void(std::vector<Statement>&, Locals, bool, bool)> checkBody;
        checkBody = [&](std::vector<Statement>& body, Locals locals, bool inSerialLoop, bool readOnly) {
            for (auto& item : body) {
                cancelled();
                checkExpression(item.expression, locals, !readOnly);
                for (const auto& argument : item.arguments) checkExpression(argument, locals, !readOnly);
                switch (item.kind) {
                case StatementKind::Declaration:
                    locals.insert(item.name);
                    break;
                case StatementKind::SymbolicDeclaration:
                    for (const auto& name : item.names) locals.insert(name);
                    break;
                case StatementKind::Assignment:
                case StatementKind::IndexedAssignment:
                    if (!readOnly && (loopIterator(item.name) || !locals.contains(item.name))) {
                        const bool array = item.declaredType == Type::RealMatrix || item.declaredType == Type::PentarnionMatrix || item.declaredType == Type::ElementMatrix || item.declaredType == Type::Tensor;
                        const auto iterator = [&](std::size_t axis,const std::string& name) {
                            return axis < item.arguments.size() && item.arguments[axis]->kind == ExprKind::Reference &&
                                item.arguments[axis]->text == name && item.arguments[axis]->type == Type::Integer;
                        };
                        std::size_t layout = 0;
                        if(inner) {
                            if(item.arguments.size()==2&&iterator(0,loop.name)&&iterator(1,inner->name))layout=4;
                            if(item.arguments.size()==2&&iterator(0,inner->name)&&iterator(1,loop.name))layout=5;
                        } else {
                            if (item.arguments.size() == 1 && iterator(0,loop.name)) layout = 1;
                            if (item.arguments.size() == 2 && iterator(0,loop.name)) layout = 2;
                            if (item.arguments.size() == 2 && iterator(1,loop.name) && !layout) layout = 3;
                        }
                        if (item.kind == StatementKind::IndexedAssignment && !loopIterator(item.name) && array && layout) {
                            item.text="parallel_disjoint";
                            const auto [prior, inserted] = outputs.emplace(item.name, layout);
                            if (!inserted && prior->second != layout)
                                add("E2711", "Parallel writes to '" + item.name + "' must all use the same disjoint indexing axis.", item.span);
                        } else mutation(item.name, item.nameSpan);
                    }
                    break;
                case StatementKind::Destructure:
                    for (const auto& name : item.names) {
                        if (loopIterator(name) || (!locals.contains(name) && m_bindings.contains(name))) {
                            if (!readOnly) mutation(name, item.span);
                        }
                        else locals.insert(name);
                    }
                    break;
                case StatementKind::For: {
                    auto innerLocals = locals;
                    if (!readOnly && loopIterator(item.name)) mutation(item.name, item.nameSpan);
                    innerLocals.insert(item.name);
                    checkBody(item.body, std::move(innerLocals), true, readOnly);
                    continue;
                }
                case StatementKind::ParallelFor: {
                    if (!readOnly && loopIterator(item.name)) mutation(item.name, item.nameSpan);
                    if (!readOnly) for (const auto& name : item.names) if (!locals.contains(name)) mutation(name, item.span);
                    auto innerLocals = locals;
                    innerLocals.insert(item.name);
                    // The nested loop has checked its own effects. Also check its reads of enclosing outputs.
                    checkBody(item.body, std::move(innerLocals), false, true);
                    continue;
                }
                case StatementKind::Break:
                    if (!readOnly && !inSerialLoop) add("E2711", "break is ambiguous in parfor. Use continue or an ordered search.", item.span);
                    break;
                case StatementKind::Return:
                    if (!readOnly) add("E2711", "return cannot leave parfor. Store the iteration result in out(" + loop.name + ").", item.span);
                    break;
                case StatementKind::TaskGroup:
                    if (!readOnly) add("E2711", "Place taskgroup outside parfor to keep independent iterations free of task communication.", item.span);
                    break;
                case StatementKind::While:
                    checkBody(item.body, locals, true, readOnly);
                    continue;
                default: break;
                }
                checkBody(item.body, locals, inSerialLoop, readOnly);
                checkBody(item.alternative, locals, inSerialLoop, readOnly);
            }
        };
        if(inner)checkBody(inner->body,{loop.name,inner->name},false,false);
        else checkBody(loop.body, {loop.name}, false, false);
        for (const auto& [name, span] : reads) if (outputs.contains(name))
            add("E2711", "parfor output '" + name + "' cannot be read inside its loop. Use an input snapshot or local temporary.", span);
        for (const auto& [name, layout] : outputs) {
            (void)layout;
            loop.names.push_back(name);
        }
    }

    static std::shared_ptr<const ValueSchema> parallelMeasurementSchema(bool stream) {
        auto schema=std::make_shared<ValueSchema>();
        for(const auto field:{"rows","workers_requested","workers_granted","workers_active","workers_peak",
                "admissions","retained_bytes","peak_retained_bytes"})
            schema->fields.push_back({field,Type::Integer,{}});
        schema->fields.push_back({"elapsed",Type::Real,{}});
        if(stream)for(const auto field:{"restored","queued","capacity","queue_high_water","received"})
            schema->fields.push_back({field,Type::Integer,{}});
        return schema;
    }

    static std::shared_ptr<const ValueSchema> taskStatusSchema(bool background=false) {
        auto schema = std::make_shared<ValueSchema>();
        for (const auto name : {"id", "parent", "cancel_requested", "completion"}) schema->fields.push_back({name, Type::Integer, {}});
        for (const auto name : {"state", "error_code", "error_message", "name"}) schema->fields.push_back({name, Type::String, {}});
        if(background)for(const auto name:{"metrics_available","operations","native_work","tasks_queued","tasks_running",
                "tasks_waiting","work_items_total","work_items_succeeded","work_items_failed","work_items_cancelled",
                "result_queue_depth","result_queue_high_water","workers_requested","workers_granted","workers_active",
                "workers_peak","retained_bytes","peak_retained_bytes"})
            schema->fields.push_back({name,Type::Integer,{}});
        if(background)for(const auto name:{"task_wait_seconds","result_queue_wait_seconds"})
            schema->fields.push_back({name,Type::Real,{}});
        return schema;
    }

    std::optional<Type> checkParallelCall(const ExprPtr& value) {
        if (m_options.languageVersion != "0.2") return {};
        const auto& name = value->text;
        const auto& arguments = value->children;
        const auto count = arguments.size();
        const auto reject = [&](std::string message) {
            add("E2712", std::move(message), value->span);
            return Type::Invalid;
        };
        const auto positional = [&] { return !hasNamedArguments(value); };
        const auto callable = [&](std::size_t index) -> std::shared_ptr<const FunctionDefinition> {
            if (index < count && arguments[index]->type == Type::Function && arguments[index]->schema)
                return arguments[index]->schema->function;
            return {};
        };
        const auto payload = [&](std::size_t index, Type type) -> const SchemaField* {
            return index < count && arguments[index]->type == type ? taskPayload(arguments[index]) : nullptr;
        };
        const auto awaitable = [&](std::size_t index) -> const SchemaField* {
            return index < count && awaitableTaskType(arguments[index]->type) ? taskPayload(arguments[index]) : nullptr;
        };
        const auto resultType = [&](const SchemaField& field) {
            value->schema = field.schema;
            return field.type;
        };
        const auto collectionType = [&](const SchemaField& field) {
            if (field.type == Type::Real || field.type == Type::Integer) return Type::RealMatrix;
            if (field.type == Type::Pentarnion) return Type::PentarnionMatrix;
            if (field.type == Type::Element && field.schema && field.schema->algebra) {
                value->schema = field.schema;
                return Type::ElementMatrix;
            }
            return Type::Invalid;
        };

        const auto exactCollectionType = [&](const SchemaField& field) {
            const auto entry = field.type == Type::Integer ? Type::BigInteger : field.type;
            if (!precisionScalarType(entry) && entry != Type::Complex)
                return reject(name + " requires integer, complex or precision scalar values.");
            value->schema = tensorSchema(entry,{});
            return Type::Tensor;
        };

        if (name == "parlimits") {
            if (count>1||!positional()||(count==1&&!checkParallelOptions(arguments[0],ParallelOptions::Limits)))
                return reject("Use parlimits([options(rows=...,solves=...,operations=...,admissions=...)]).");
            if(count==1)return Type::Void;
            auto schema=std::make_shared<ValueSchema>();
            for(const auto field:{"rows","solves","operations","admissions","native_work","output_bytes",
                    "matrix_coordinates","solution_coordinates","retained_solution_coordinates"})
                schema->fields.push_back({field,Type::Integer,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }

        if (name == "spawn" || name == "background") {
            const auto function = callable(0);
            if (!function || !positional()) return reject("Use " + name + "(@function, positional_arguments...) with a known function signature.");
            if (count - 1 != function->parameters.size()) return reject(name + " arguments must match the function's parameter count.");
            for (std::size_t index = 0; index < function->parameters.size(); ++index) {
                const auto& argument = arguments[index + 1];
                if (containsScopedResource(argument->type, argument->schema))
                    return reject("A task-bound guard cannot be passed to a new task.");
                if (!parallelArgumentMatches(function->parameters[index], argument->type, argument->schema))
                    return reject(name + " argument " + std::to_string(index + 1) + " differs from the function's parameter type or schema.");
            }
            value->schema = taskPayload(function->result, function->resultSchema);
            return name == "spawn" ? Type::Future : Type::BackgroundJob;
        }
        if (name == "await" || name == "cancel" || name == "taskinfo") {
            const auto* field = awaitable(0);
            const bool wait = name == "await";
            if (wait && taskGuardInScope()) return reject("Release the mutex guard before awaiting a task.");
            if (!field || !positional() || (count != 1 && (!wait || count != 2)))
                return reject("Use " + name + " with one typed future or background job" + (wait ? " and, optionally, options(timeout=...)." : "."));
            if (count == 2 && !checkParallelOptions(arguments[1], ParallelOptions::Wait)) return Type::Invalid;
            if (wait) return resultType(*field);
            if (name == "cancel") return Type::Integer;
            value->schema = taskStatusSchema(arguments[0]->type==Type::BackgroundJob);
            return Type::Record;
        }
        if (name == "await_all" || name == "await_any") {
            if (taskGuardInScope()) return reject("Release the mutex guard before awaiting tasks.");
            if (!count || count > 16 || !positional()) return reject("Use " + name + " with one to sixteen positional typed futures.");
            auto tuple = std::make_shared<ValueSchema>();
            for (std::size_t index = 0; index < count; ++index) {
                const auto* field = payload(index, Type::Future);
                if (!field) return reject(name + " requires typed futures.");
                tuple->elements.push_back(*field);
            }
            if (name == "await_any") return Type::Integer;
            value->schema = std::move(tuple);
            return Type::Tuple;
        }
        if (name == "task_then") {
            const auto* field = payload(0, Type::Future);
            const auto function = callable(1);
            if (!field || !function || !positional() || count < 2 || count > 3)
                return reject("Use task_then(future, @continuation[, options(...)]) with a known continuation signature.");
            const bool empty = field->type == Type::Void;
            if (function->parameters.size() != (empty ? 0u : 1u) ||
                (!empty && !parallelArgumentMatches(function->parameters[0], field->type, field->schema)))
                return reject("The continuation parameter must match the predecessor result, or be omitted for a void result.");
            if (count == 3 && !checkParallelOptions(arguments[2], ParallelOptions::Continuation)) return Type::Invalid;
            value->schema = taskPayload(function->result, function->resultSchema);
            return Type::Future;
        }
        if (name == "parhistogram") {
            const auto realVector = [](Type type) {
                return type == Type::IntegerRange || type == Type::RealRange ||
                    type == Type::RealMatrix || type == Type::LogicalMatrix;
            };
            if (!positional() || count < 2 || count > 3 ||
                !realVector(arguments[0]->type) || !realVector(arguments[1]->type))
                return reject("Use parhistogram(samples, increasing_edges[, options(...)]).");
            if (count == 3 && !checkParallelOptions(arguments[2], ParallelOptions::Map)) return Type::Invalid;
            auto schema = std::make_shared<ValueSchema>();
            for (const auto field : {"counts", "edges", "centers", "density"}) schema->fields.push_back({field, Type::RealMatrix, {}});
            for (const auto field : {"included", "excluded"}) schema->fields.push_back({field, Type::Integer, {}});
            value->schema = schema;
            return Type::Record;
        }
        if(name=="parbatchinfo") {
            if(!payload(0,Type::TaskBatch)||!positional()||count!=1)
                return reject("Use parbatchinfo with one typed task batch.");
            value->schema=parallelMeasurementSchema(false);
            return Type::Record;
        }
        if (name == "parreceive" || name == "parclose" || name == "parstreaminfo") {
            const auto* field = payload(0, Type::TaskResource);
            if (!field || arguments[0]->schema->taskResource != "stream" || !positional() ||
                (count != 1 && (name != "parreceive" || count != 2)) || taskGuardInScope())
                return reject("Use " + name + " with a result stream outside any held mutex guard.");
            if (count == 2 && !checkParallelOptions(arguments[1], ParallelOptions::Wait)) return Type::Invalid;
            if (name == "parclose") return Type::Void;
            if (name == "parstreaminfo") {
                value->schema=parallelMeasurementSchema(true);
                return Type::Record;
            }
            auto schema=std::make_shared<ValueSchema>();
            schema->fields={{"row",Type::Integer,{}},{"completion",Type::Integer,{}},{"state",Type::String,{}},
                {"error_code",Type::String,{}},{"error_message",Type::String,{}}};
            schema->fields.push_back({"value",field->type,field->schema});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if (name == "parmap" || name == "parmap_async" || name == "parfilter" || name == "parfilter_exact" || name == "parcheckpoint") {
            if (taskGuardInScope()) return reject("Release the mutex guard before entering a parallel collection operation.");
            const auto function = callable(0);
            const bool checkpoint = name == "parcheckpoint";
            const auto required = checkpoint ? 3u : 2u;
            if (!function || !positional() || count < required || count > required + 1 || function->parameters.size() != 1 ||
                (checkpoint && arguments[2]->type != Type::String))
                return reject("Use " + name + "(@function, range_or_vector" + (checkpoint ? ", path" : "") +
                    "[, options(...)]) with a one-parameter function.");
            if (count > required && !checkParallelOptions(arguments[required],
                name == "parmap_async" ? ParallelOptions::Stream : ParallelOptions::Map)) return Type::Invalid;
            const auto& input = arguments[1];
            if (!checkParallelCollectionAxis(value, input, count > required ? arguments[required] : nullptr,
                                             function->parameters.front())) return Type::Invalid;
            if (name == "parfilter_exact") {
                if (function->result!=Type::Integer || (input->type!=Type::IntegerRange && input->type!=Type::Tensor))
                    return reject("parfilter_exact requires an integer predicate and an integer range or a typed tensor.");
                value->schema = input->type==Type::Tensor ?
                    tensorSchema(input->schema->tensorEntryType,{},input->schema->algebra) : tensorSchema(Type::BigInteger,{});
                return Type::Tensor;
            }
            if (name == "parfilter") {
                if(input->type==Type::Tensor)return reject("Use parfilter_exact to filter a typed tensor.");
                if (function->result != Type::Integer) return reject("A parfilter predicate must return an integer truth value.");
                if (input->type == Type::ElementMatrix) {
                    if (!input->schema) return reject("Qualified algebra filtering requires a known algebra definition.");
                    auto output = std::make_shared<ValueSchema>(*input->schema);
                    output->shape.clear();
                    value->schema = std::move(output);
                    return Type::ElementMatrix;
                }
                if (input->type == Type::LogicalMatrix || input->type == Type::PentarnionMatrix) return input->type;
                return Type::RealMatrix;
            }
            value->schema = taskPayload(function->result, function->resultSchema);
            if (name == "parmap_async") {
                if (function->result == Type::Void || containsLiveTaskType(function->result,function->resultSchema))
                    return reject("A parallel result stream requires an ordinary typed callback result.");
                const auto descriptor=value->schema;
                value->schema=taskResourceSchema("stream",&descriptor->elements.front());
                return Type::TaskResource;
            }
            return Type::TaskBatch;
        }
        if (name == "parat" || name == "parcount" || name == "parvalues" || name == "parvalues_exact" || name == "parstatus" || name == "parnext") {
            const auto* field = payload(0, Type::TaskBatch);
            const bool indexed = name == "parat" || name == "parstatus";
            const bool next = name == "parnext";
            const bool valid = field && positional() && (indexed ? count == 2 : count == 1 || (next && count == 2));
            if (!valid || (count == 2 && arguments[1]->type != Type::Integer))
                return reject("Use " + name + " with a typed task batch" + (indexed || next ? " and an integer index or completion cursor." : "."));
            if (name == "parat") return resultType(*field);
            if (name == "parcount" || next) return Type::Integer;
            if (name == "parstatus") { value->schema = taskStatusSchema(); return Type::Record; }
            if (name == "parvalues_exact") return exactCollectionType(*field);
            const auto collected = collectionType(*field);
            if (collected != Type::Invalid) return collected;
            return reject("parvalues collects real, Pentarnion or qualified algebra scalars. Use parat for other typed results.");
        }
        if (name == "parfold" || name == "parscan" || name == "parscan_exact" || name == "parscan_batch") {
            const auto function = callable(0);
            const auto* field = payload(1, Type::TaskBatch);
            if (!function || !field || !positional() || count < 3 || count > 4 || function->parameters.size() != 2)
                return reject("Use " + name + "(@combine, batch, identity[,options(mode=...)]) with a two-parameter callback.");
            const auto& initial = arguments[2];
            if (field->type == Type::Void || function->result != field->type || initial->type != field->type ||
                !compatibleSchema(field->schema, initial->schema) || !compatibleSchema(field->schema, function->resultSchema))
                return reject("The reduction identity, batch entries and callback result must share a non-void type and schema.");
            for (const auto& parameter : function->parameters)
                if (!parallelArgumentMatches(parameter, field->type, field->schema))
                    return reject("Both reduction parameters must accept the batch entry type and schema.");
            if (count == 4 && !checkParallelOptions(arguments[3],
                name=="parfold"?ParallelOptions::Reduction:ParallelOptions::Scan)) return Type::Invalid;
            if (name == "parscan_exact") return exactCollectionType(*field);
            if (name == "parscan_batch") {
                value->schema=taskPayload(field->type,field->schema);
                return Type::TaskBatch;
            }
            if (name == "parscan") {
                const auto collected = collectionType(*field);
                if (collected == Type::Invalid) return reject("parscan collects prefixes of real, Pentarnion or qualified algebra scalars.");
                return collected;
            }
            return resultType(*field);
        }
        return {};
    }
