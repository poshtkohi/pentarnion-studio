    static const SchemaField* mlField(const std::shared_ptr<const ValueSchema>& descriptor,
                                     std::string_view name) {
        if (!descriptor) return nullptr;
        const auto found = std::find_if(descriptor->fields.begin(), descriptor->fields.end(),
            [&](const SchemaField& field) { return field.name == name; });
        return found == descriptor->fields.end() ? nullptr : &*found;
    }

    static ExprPtr mlOptionExpression(const ExprPtr& options, std::string_view name) {
        if (!options || options->kind != ExprKind::Call || options->text != "options") return {};
        const auto key = std::find(options->argumentNames.begin(), options->argumentNames.end(), name);
        if (key == options->argumentNames.end()) return {};
        const auto position = static_cast<std::size_t>(key - options->argumentNames.begin());
        return position < options->children.size() ? options->children[position] : ExprPtr{};
    }

    static MlTensorSchema mlModelFloat() {
        MlTensorSchema schema;
        schema.entry = Type::Real;
        schema.arrayHost = Type::RealMatrix;
        return schema;
    }

    static bool mlTrainableFloat(const MlTensorSchema& schema) {
        return (schema.entry == Type::Invalid || schema.entry == Type::Real) &&
               (schema.dtype.empty() || schema.dtype == "float32" || schema.dtype == "float64") &&
               !schema.algebra;
    }

    std::optional<MlTensorSchema> mlModelTensor(const ExprPtr& expr, bool native) {
        auto result = mlModelFloat();
        if (expr->type == Type::MlTensor) {
            result = mlDescriptor(expr);
            return mlFloating(result) ? std::optional<MlTensorSchema>(std::move(result)) : std::nullopt;
        }
        if (!native) return {};
        result.dtype = "float64";
        if (expr->type == Type::Real || expr->type == Type::Integer || mlAlgebraEntry(expr->type)) {
            if (mlAlgebraEntry(expr->type)) result.entry = expr->type;
            result.dimensions = MlTensorSchema::Dimensions{};
        } else if (expr->type == Type::RealMatrix || expr->type == Type::PentarnionMatrix ||
                   expr->type == Type::ElementMatrix) {
            result.arrayHost = expr->type;
            if (expr->type != Type::RealMatrix)
                result.entry = expr->type == Type::PentarnionMatrix ? Type::Pentarnion : Type::Element;
            const auto shape = universalExpressionShape(expr);
            result.dimensions = shape.size() == 2 ? mlDimensions(shape) : MlTensorSchema::Dimensions(2);
        } else if (expr->type == Type::Tensor && expr->schema) {
            result.entry = expr->schema->tensorEntryType;
            result.arrayHost = Type::Tensor;
            if (!expr->schema->shape.empty()) result.dimensions = mlDimensions(expr->schema->shape);
        } else return {};
        if (expr->schema) result.algebra = expr->schema->algebra;
        if (result.entry == Type::Pentarnion) result.gamma = m_result.program.gamma;
        return mlFloating(result) ? std::optional<MlTensorSchema>(std::move(result)) : std::nullopt;
    }

    std::shared_ptr<const FunctionDefinition> mlFullCallable(const ExprPtr& expr) const {
        if (!expr || expr->type != Type::Function) return {};
        auto signature = expr->function ? expr->function : expr->schema ? expr->schema->function : nullptr;
        if (expr->kind == ExprKind::Group && !expr->children.empty()) return mlFullCallable(expr->children.front());
        if (signature && !signature->body.empty()) return signature;
        const auto bound = m_bindings.find(expr->text);
        if (bound != m_bindings.end() && bound->second.function && !bound->second.function->body.empty())
            return bound->second.function;
        if (signature) {
            const auto original = m_bindings.find(signature->name);
            if (original != m_bindings.end() && original->second.function &&
                !original->second.function->body.empty()) return original->second.function;
        }
        return signature;
    }

    static bool mlModelSignature(const FunctionDefinition& fn) {
        return !fn.native && fn.result == Type::MlTensor && fn.results.empty() &&
            std::all_of(fn.parameters.begin(), fn.parameters.end(), [](const OdeVariable& parameter) {
                return parameter.type == Type::MlTensor;
            }) &&
            std::all_of(fn.parameterDefaults.begin(), fn.parameterDefaults.end(), [](const ExprPtr& arg) {
                return !arg;
            });
    }

    static bool mlModelSameShape(const MlTensorSchema& a, const MlTensorSchema& b) {
        if (!a.dimensions || !b.dimensions) return true;
        if (a.dimensions->size() != b.dimensions->size()) return false;
        for (std::size_t axis = 0; axis < a.dimensions->size(); ++axis) {
            const auto x = (*a.dimensions)[axis], y = (*b.dimensions)[axis];
            if (x && y && x != y) return false;
        }
        return true;
    }

    using MlGraphSlots = std::unordered_map<std::string, MlTensorSchema>;
    struct MlGraphCheck {
        std::vector<const FunctionDefinition*> active;
        unsigned nodes = 0;
        std::string_view diagnostic = "E2784";
    };

    std::optional<MlTensorSchema> mlGraphError(const MlGraphCheck& graph, std::string message, SourceSpan span) {
        if (!graph.diagnostic.empty()) add(graph.diagnostic, std::move(message), span);
        return {};
    }

    static bool mlModeCondition(const ExprPtr& expr) {
        if (!expr) return false;
        if (expr->kind == ExprKind::Call)
            return expr->text == "mlistraining" && expr->children.empty();
        return (expr->kind == ExprKind::Group ||
                (expr->kind == ExprKind::Unary && (expr->text == "!" || expr->text == "~"))) &&
               expr->children.size() == 1 && mlModeCondition(expr->children.front());
    }

    std::optional<MlTensorSchema> mlGraphBody(const std::vector<Statement>& body, MlGraphSlots slots,
                                              MlGraphCheck& graph, SourceSpan owner) {
        for (const auto& statement : body) {
            if (++graph.nodes > 4096) return mlGraphError(graph, "ML forward graph exceeds 4096 statements and expressions.", statement.span);
            if (statement.kind == StatementKind::Declaration && statement.declaredType == Type::MlTensor) {
                auto value = mlGraphExpr(statement.expression, slots, graph);
                if (!value) return {};
                slots.insert_or_assign(statement.name, std::move(*value));
                continue;
            }
            if (statement.kind == StatementKind::Return)
                return mlGraphExpr(statement.expression, slots, graph);
            if (statement.kind == StatementKind::If && mlModeCondition(statement.expression) &&
                !statement.alternative.empty()) {
                auto yes = mlGraphBody(statement.body, slots, graph, statement.span);
                if (!yes) return {};
                const auto no = mlGraphBody(statement.alternative, slots, graph, statement.span);
                if (!no) return {};
                if (!mlModelSameShape(*yes, *no) || !mlCompatibleEntry(*yes, *no))
                    return mlGraphError(graph, "Training and evaluation branches must return compatible shapes, dtypes and algebras.", statement.span);
                if (yes->entry == Type::Invalid) yes->entry = no->entry;
                if (yes->dtype.empty()) yes->dtype = no->dtype;
                if (!yes->algebra) yes->algebra = no->algebra;
                if (!yes->gamma) yes->gamma = no->gamma;
                if (!no->dimensions || !yes->dimensions) yes->dimensions.reset();
                else for (std::size_t axis = 0; axis < yes->dimensions->size(); ++axis)
                    if ((*yes->dimensions)[axis] != (*no->dimensions)[axis]) (*yes->dimensions)[axis].reset();
                return yes;
            }
            return mlGraphError(graph, "An ML function supports tensor locals, return, and if (mlistraining()) with two returning branches. Move loops, writes and host work outside it.", statement.span);
        }
        return mlGraphError(graph, "An ML function must return a tensor on every supported path.", owner);
    }

    std::optional<MlTensorSchema> mlGraphFunction(const FunctionDefinition& fn,
                            const std::vector<MlTensorSchema>& args, MlGraphCheck& graph, SourceSpan site) {
        if (!mlModelSignature(fn) || args.size() != fn.parameters.size())
            return mlGraphError(graph, "ML functions need one explicit mltensor type per argument and one mltensor result.", site);
        if (!fn.captureNames.empty())
            return mlGraphError(graph, "Bind ML parameters and constants explicitly. A model or objective cannot capture workspace state.", site);
        if (fn.body.empty()) return fn.resultSchema && fn.resultSchema->ml ? *fn.resultSchema->ml : MlTensorSchema{};
        if (graph.active.size() >= 16 || std::find(graph.active.begin(), graph.active.end(), &fn) != graph.active.end())
            return mlGraphError(graph, "ML helper calls cannot be recursive or exceed depth 16.", site);
        graph.active.push_back(&fn);
        MlGraphSlots slots;
        for (std::size_t i = 0; i < args.size(); ++i) slots.emplace(fn.parameters[i].name, args[i]);
        auto result = mlGraphBody(fn.body, std::move(slots), graph, fn.span);
        graph.active.pop_back();
        return result;
    }

    std::optional<MlTensorSchema> mlGraphExpr(const ExprPtr& expr, const MlGraphSlots& slots,
                                              MlGraphCheck& graph) {
        if (!expr) return {};
        if (++graph.nodes > 4096)
            return mlGraphError(graph, "ML forward graph exceeds 4096 statements and expressions.", expr->span);
        if (expr->kind == ExprKind::Reference) {
            if (const auto binding = slots.find(expr->text); binding != slots.end()) return binding->second;
            return mlGraphError(graph, "Bind this value as a named ML input, parameter or constant: " + expr->text + ".", expr->span);
        }
        if (expr->kind == ExprKind::Group) return mlGraphExpr(expr->children.front(), slots, graph);
        if (expr->kind == ExprKind::Binary && (expr->text == "+" || expr->text == "-")) {
            const auto left = mlGraphExpr(expr->children[0], slots, graph);
            if (!left) return {};
            const auto right = mlGraphExpr(expr->children[1], slots, graph);
            if (!right) return {};
            return mlAlgebraSchema(expr->text == "+" ? "mladd" : "mlsub", *left, &*right, expr->span, graph.diagnostic);
        }
        if (expr->kind != ExprKind::Call)
            return mlGraphError(graph, "Use explicit ML tensor operations such as mladd, mlmul, and mlmatmul in the forward graph.", expr->span);
        const auto& name = expr->text;
        const auto& args = expr->children;
        const bool elementwise = name == "mlmul";
        const bool loss = name == "mlmse" || name == "mlbce_logits";
        const bool matmul = name == "mlmatmul";
        const bool pageMatmul = name == "mlpagematmul";
        const bool unary = name == "mltanh" || name == "mlrelu";
        const bool reduction = name == "mlsum" || name == "mlmean";
        const bool algebra = mlAlgebraCall(name);
        const bool reshape = name == "mlreshape";
        if (!(elementwise || loss || matmul || pageMatmul || unary || reduction || algebra || reshape)) {
            const auto helper = m_bindings.find(name);
            if (helper == m_bindings.end() || !helper->second.function)
                return mlGraphError(graph, "Unsupported ML graph call: " + name + ". Keep host reads, I/O and nondifferentiable operations outside the model.", expr->span);
            std::vector<MlTensorSchema> arguments;
            for (const auto& item : args) {
                auto result = mlGraphExpr(item, slots, graph);
                if (!result) return {};
                arguments.push_back(std::move(*result));
            }
            return mlGraphFunction(*helper->second.function, arguments, graph, expr->span);
        }
        if (args.empty()) return {};
        auto a = mlGraphExpr(args[0], slots, graph);
        if (!a) return {};
        if (algebra) {
            if (name == "mlcoords") return mlAlgebraSchema(name, *a, nullptr, expr->span, graph.diagnostic);
            if (args.size() != 2) return {};
            if (name == "mlscale" && args[1]->type != Type::MlTensor) {
                if (!constantDefault(args[1]) && !mlModeCondition(args[1]))
                    return mlGraphError(graph, "ML scaling requires a real scalar tensor or a finite scalar literal expression.", expr->span);
                return a;
            }
            const auto b = mlGraphExpr(args[1], slots, graph);
            if (!b) return {};
            return mlAlgebraSchema(name, *a, &*b, expr->span, graph.diagnostic);
        }
        if (unary || loss || matmul || elementwise) {
            if (!mlTrainableFloat(*a))
                return mlGraphError(graph, "This graph operation requires real floating ML tensors. Use mlcoords for coefficient operations.", expr->span);
            a->entry = Type::Real;
        }
        if (unary) return a;
        if (reshape) {
            if (args.size() != 2 || args[1]->kind != ExprKind::MatrixLiteral || !constantDefault(args[1]))
                return mlGraphError(graph, "ML graph reshape requires a literal shape vector.", expr->span);
            auto shape = MlTensorSchema::Dimensions{};
            for (const auto& cell : args[1]->children) {
                const auto extent = universalIntegerLiteral(cell);
                if (!extent || *extent < 0)
                    return mlGraphError(graph, "ML graph reshape needs nonnegative integer dimensions.", cell->span);
                shape.push_back(static_cast<std::size_t>(*extent));
            }
            if (shape.size() > 8)
                return mlGraphError(graph, "An ML tensor has at most eight logical dimensions.", expr->span);
            a->dimensions = std::move(shape);
            a->arrayHost = Type::Tensor;
            return a;
        }
        if (reduction) {
            if (args.size() == 1) a->dimensions = MlTensorSchema::Dimensions{};
            else {
                const auto axis = universalIntegerLiteral(args[1]);
                const auto keep = args.size() == 3 ? universalIntegerLiteral(args[2]) : std::optional<long long>(0);
                if (!axis || *axis < 1 || !keep || (*keep != 0 && *keep != 1))
                    return mlGraphError(graph, "Use a literal one-based axis and literal keep_dimension in an ML graph.", expr->span);
                if (a->dimensions) {
                    if (static_cast<std::uint64_t>(*axis) > a->dimensions->size())
                        return mlGraphError(graph, "ML reduction axis is outside the bound tensor rank.", args[1]->span);
                    const auto selected = a->dimensions->begin() + (*axis - 1);
                    if (*keep) *selected = 1;
                    else a->dimensions->erase(selected);
                }
            }
            return a;
        }
        if (args.size() != 2) return {};
        const auto b = mlGraphExpr(args[1], slots, graph);
        if (!b) return {};
        if(pageMatmul)return mlPageMatmulSchema(*a,*b,expr->span,graph.diagnostic);
        if (!mlTrainableFloat(*b))
            return mlGraphError(graph, "This graph operation requires real floating ML tensors. Use mlcoords for coefficient operations.", expr->span);
        if (!a->dtype.empty() && !b->dtype.empty() && a->dtype != b->dtype)
            return mlGraphError(graph, "The bound ML tensor dtypes must agree in this operation.", expr->span);
        if (a->dtype.empty()) a->dtype = b->dtype;
        if (loss) {
            if (!mlModelSameShape(*a, *b))
                return mlGraphError(graph, "ML loss requires identical prediction and target shapes. Loss broadcasting is forbidden.", expr->span);
            a->dimensions = MlTensorSchema::Dimensions{};
        } else if (matmul) {
            if ((a->dimensions && a->dimensions->size() != 2) || (b->dimensions && b->dimensions->size() != 2))
                return mlGraphError(graph, "ML matrix multiplication requires rank two for both operands.", expr->span);
            if (a->dimensions && b->dimensions && a->dimensions->back() && b->dimensions->front() &&
                a->dimensions->back() != b->dimensions->front())
                return mlGraphError(graph, "ML matrix multiplication has incompatible inner feature dimensions.", expr->span);
            a->dimensions = MlTensorSchema::Dimensions{a->dimensions ? a->dimensions->front() : std::nullopt,
                b->dimensions ? b->dimensions->back() : std::nullopt};
            if (b->arrayHost == Type::Tensor) a->arrayHost = Type::Tensor;
        } else {
            if (!mlBroadcastCompatible(*a, *b))
                return mlGraphError(graph, "The bound ML tensor shapes are not broadcast-compatible.", expr->span);
            if (a->dimensions && a->dimensions->empty()) a->arrayHost = b->arrayHost;
            a->dimensions = mlBroadcastShape(*a, *b);
        }
        return a;
    }

    void mlInferCall(const ExprPtr& call, const FunctionDefinition& fn) {
        const auto result=mlDescriptor(call);
        if (!mlModelSignature(fn) || fn.body.empty() ||
            (result.entry != Type::Invalid && result.dimensions &&
                (result.entry != Type::Element || result.algebra))) return;
        std::vector<MlTensorSchema> arguments;
        for (const auto& child : call->children) {
            auto argument=mlDescriptor(child);
            if (argument.entry == Type::Invalid || !mlFloating(argument)) return;
            arguments.push_back(std::move(argument));
        }
        // Ordinary functions may contain statements that a checked graph
        // cannot specialize. Retain their declared schema in this case.
        MlGraphCheck graph;
        graph.diagnostic={};
        if (auto inferred=mlGraphFunction(fn,arguments,graph,call->span))
            call->schema=mlValueSchema(std::move(*inferred));
    }

    static std::optional<MlBindingKind> mlBindingKind(std::string_view name) {
        if (name == "mlinput_like") return MlBindingKind::Input;
        if (name == "mlparameter") return MlBindingKind::Parameter;
        if (name == "mlconstant") return MlBindingKind::Constant;
        return {};
    }

    static std::shared_ptr<ValueSchema> mlMetricsSchema() {
        auto metrics = std::make_shared<ValueSchema>();
        for (auto name : {"mse", "mae", "accuracy", "loss"})
            metrics->fields.push_back({name, Type::Real, {}});
        return metrics;
    }

    std::optional<Type> checkMlModelCall(const ExprPtr& value) {
        if (m_options.languageVersion != "0.2") return {};
        const std::string& name = value->text;
        const auto kind = mlBindingKind(name);
        if (!kind && name != "mlbuild" && name != "mlpredict" && name != "mlfit" &&
            name != "mlvaluegrad" && name != "mlstep" && name != "mlparams" && name != "mlcontext" &&
            name != "mlsave" && name != "mlload" && name != "mlistraining") return {};
        const auto& args = value->children;
        const std::size_t n = args.size();
        const auto isType = [&](std::size_t index, Type type) {
            return index < n && args[index]->type == type;
        };
        const auto options = [&](std::size_t index) { return n == index || isType(index, Type::Record); };
        const auto bad = [&](std::string message, std::optional<SourceSpan> span = std::nullopt) {
            add("E2784", std::move(message), span.value_or(value->span));
            return Type::Invalid;
        };
        const auto record = [&](std::vector<SchemaField> fields) {
            auto schema = std::make_shared<ValueSchema>();
            schema->fields = std::move(fields);
            value->schema = std::move(schema);
            return Type::Record;
        };
        if (hasNamedArguments(value))
            return bad("Supply positional arguments and put names inside options(...).");
        if (name == "mlistraining")
            return n == 0 ? Type::Integer : bad("Use mlistraining() to query the current ML training mode.");
        if (kind) {
            if (n == 0 || n > (*kind == MlBindingKind::Input ? 2u : 1u) || !options(1))
                return bad("Supply a real or algebra floating tensor, with optional variable_batch for mlinput_like.");
            auto tensor = mlModelTensor(args[0], true);
            if (!tensor) return bad("Model bindings require real or algebra floating coordinates.", args[0]->span);
            const auto concrete = mlValueSchema(*tensor);
            bool variableBatch = *kind == MlBindingKind::Input;
            if (n == 2 && args[1]->schema) {
                for (const auto& field : args[1]->schema->fields)
                    if (field.name != "variable_batch" || field.type != Type::Integer)
                        return bad("mlinput_like accepts options(variable_batch=0 or 1).", args[1]->span);
                if (const auto option = mlOptionExpression(args[1], "variable_batch")) {
                    const auto literal = universalIntegerLiteral(option);
                    if (literal && *literal != 0 && *literal != 1)
                        return bad("variable_batch must be 0 or 1.", option->span);
                    if (literal) variableBatch = *literal != 0;
                }
            }
            if (variableBatch && tensor->dimensions && !tensor->dimensions->empty())
                tensor->dimensions->front().reset();
            auto binding = mlValueSchema(std::move(*tensor));
            binding->mlBinding = *kind;
            binding->fields = {{"kind", Type::String, {}}, {"value", Type::MlTensor, concrete},
                {"variable_batch", Type::Integer, {}}};
            value->schema = std::move(binding);
            return Type::Record;
        }

        if (name == "mlbuild" || name == "mlload") {
            const bool build = name == "mlbuild";
            if (n < 2 || n > 3 || !isType(0, Type::Function) ||
                !isType(1, build ? Type::Record : Type::String) || !options(2))
                return bad(build ? "Use mlbuild(@forward, options(formal=mlinput_like(...), ...)[,options(device=...)])."
                                 : "Use mlload(@forward, path[, options(device=...)]).");
            const auto forward = mlFullCallable(args[0]);
            if (!forward || !mlModelSignature(*forward) || forward->parameters.empty())
                return bad("Use a checked forward function with explicit mltensor formals and one mltensor result.", args[0]->span);
            auto model = std::make_shared<ValueSchema>();
            model->function = callableSchema(forward)->function;
            std::vector<MlTensorSchema> input;
            if (build) {
                if (!args[1]->schema) return bad("A model requires a checked record of named formal bindings.", args[1]->span);
                for (const auto& formal : forward->parameters) {
                    const auto* field = mlField(args[1]->schema, formal.name);
                    if (!field)
                        return bad("Missing ML binding for formal argument " + formal.name + ".", args[1]->span);
                    if (field->type != Type::Record || !field->schema || !field->schema->ml ||
                        field->schema->mlBinding == MlBindingKind::None)
                        return bad("Use mlinput_like, mlparameter, or mlconstant for the binding named " + formal.name + ".", args[1]->span);
                    model->fields.push_back(*field);
                    input.push_back(*field->schema->ml);
                }
                if (model->fields.size() != args[1]->schema->fields.size()) {
                    for (const auto& field : args[1]->schema->fields)
                        if (!mlField(model, field.name)) return bad("Surplus ML binding: " + field.name + ".", args[1]->span);
                }
            } else {
                input.resize(forward->parameters.size());
                if (n == 3) {
                    if (const auto* prototype = mlField(args[2]->schema, "schema"); prototype &&
                        prototype->type == Type::MlModel && prototype->schema) {
                        model->fields = prototype->schema->fields;
                        for (std::size_t i = 0; i < forward->parameters.size(); ++i) {
                            const auto* field = mlField(prototype->schema, forward->parameters[i].name);
                            if (!field || !field->schema || !field->schema->ml)
                                return bad("The model prototype does not match the forward signature.", args[2]->span);
                            input[i] = *field->schema->ml;
                        }
                    }
                }
            }
            MlGraphCheck graph;
            auto inferred = mlGraphFunction(*forward, input, graph, args[0]->span);
            if (!inferred) return Type::Invalid;
            model->ml = std::make_shared<MlTensorSchema>(std::move(*inferred));
            value->schema = std::move(model);
            return Type::MlModel;
        }

        if(name=="mlcontext")return n==1&&isType(0,Type::MlModel)?Type::String:bad("Use mlcontext(model).");

        if (name == "mlparams") {
            if (n != 1 || !isType(0, Type::MlModel)) return bad("Use mlparams(model).");
            std::vector<SchemaField> fields;
            if (args[0]->schema) {
                std::unordered_set<const ValueSchema*> identities;
                for (const auto& field : args[0]->schema->fields)
                    if (field.schema && field.schema->mlBinding == MlBindingKind::Parameter &&
                        identities.insert(field.schema.get()).second)
                        fields.push_back({field.name, Type::MlTensor, mlValueSchema(*field.schema->ml)});
            }
            return record(std::move(fields));
        }

        if (name == "mlsave") {
            if (n < 2 || n > 3 || !isType(0, Type::MlModel) || !isType(1, Type::String) || !options(2))
                return bad("Use mlsave(model, path[, options(...)]) or save the model field of a fit result.");
            return Type::Integer;
        }

        if (name == "mlvaluegrad") {
            if (n < 3 || n > 4 || !isType(0, Type::Function) || !isType(1, Type::Record) ||
                !isType(2, Type::Record) || !options(3))
                return bad("Use mlvaluegrad(@objective, named_parameters, named_batch[, options(...) ]).");
            const auto objective = mlFullCallable(args[0]);
            if (!objective || !mlModelSignature(*objective))
                return bad("The objective needs a checked mltensor function signature.", args[0]->span);
            if (!args[1]->schema || !args[2]->schema || args[1]->schema->fields.empty())
                return bad("Use a nonempty checked parameter record and a checked batch record.", args[1]->span);
            auto gradients = std::make_shared<ValueSchema>();
            auto used = std::make_shared<ValueSchema>();
            std::vector<MlTensorSchema> input;
            for (const auto& formal : objective->parameters) {
                const auto* parameter = mlField(args[1]->schema, formal.name);
                const auto* batch = mlField(args[2]->schema, formal.name);
                if (!!parameter == !!batch)
                    return bad(parameter ? "Duplicate objective binding: " + formal.name + "."
                                         : "Missing objective binding: " + formal.name + ".");
                const auto& field = parameter ? *parameter : *batch;
                if (field.type != Type::MlTensor || (field.schema && field.schema->ml && !mlFloating(*field.schema->ml)))
                    return bad("Objective binding " + formal.name + " must be a real or algebra floating ML tensor.");
                const auto tensor = field.schema && field.schema->ml ? *field.schema->ml : MlTensorSchema{};
                input.push_back(tensor);
                if (parameter) {
                    gradients->fields.push_back({formal.name, Type::MlTensor, mlValueSchema(tensor)});
                    used->fields.push_back({formal.name, Type::Integer, {}});
                }
            }
            if (input.size() != args[1]->schema->fields.size() + args[2]->schema->fields.size())
                return bad("The objective received a surplus named binding.");
            MlGraphCheck graph;
            auto loss = mlGraphFunction(*objective, input, graph, args[0]->span);
            if (!loss) return Type::Invalid;
            if (!mlTrainableFloat(*loss) || (loss->dimensions && !loss->dimensions->empty()))
                return bad("The objective must return one rank-zero real floating ML tensor.", args[0]->span);
            loss->entry = Type::Real;
            loss->dimensions = MlTensorSchema::Dimensions{};
            return record({{"loss", Type::MlTensor, mlValueSchema(std::move(*loss))},
                {"gradients", Type::Record, gradients}, {"used", Type::Record, used}, {"unused", Type::String, {}}});
        }

        if (name == "mlstep") {
            if (n < 2 || n > 3 || !isType(0, Type::Record) || !isType(1, Type::Record) || !options(2))
                return bad("Use mlstep(named_parameters, named_gradients[, options(...) ]).");
            if (const auto gradients = args[1]->schema; gradients && args[0]->schema)
                for (const auto& gradient : gradients->fields) {
                    const auto* parameter = mlField(args[0]->schema, gradient.name);
                    if (!parameter || parameter->type != Type::MlTensor || gradient.type != Type::MlTensor)
                        return bad("Gradient " + gradient.name + " has no named ML tensor parameter.", args[1]->span);
                    if (parameter->schema && parameter->schema->ml && gradient.schema && gradient.schema->ml &&
                        (!mlModelSameShape(*parameter->schema->ml, *gradient.schema->ml) ||
                         !mlCompatibleEntry(*parameter->schema->ml, *gradient.schema->ml)))
                        return bad("Gradient " + gradient.name + " must match its parameter's shape, dtype and algebra.", args[1]->span);
                }
            return record({{"params", Type::Record, args[0]->schema}, {"state", Type::Record, {}}});
        }

        const bool fitting = name == "mlfit";
        if (n < (fitting ? 3u : 2u) || n > (fitting ? 4u : 3u) ||
            !isType(0, Type::MlModel) || !isType(1, Type::Record) || !options(fitting ? 3u : 2u))
            return bad(fitting ? "Use mlfit(model, named_inputs, targets[, options(...) ])."
                               : "Use mlpredict(model, named_inputs[, options(...) ]).");
        const auto model = args[0]->schema;
        auto output = model && model->ml ? *model->ml : MlTensorSchema{};
        if (model && !model->fields.empty() && args[1]->schema) {
            std::size_t expectedInputs = 0;
            for (const auto& binding : model->fields) {
                if (!binding.schema || binding.schema->mlBinding != MlBindingKind::Input) continue;
                ++expectedInputs;
                const auto* input = mlField(args[1]->schema, binding.name);
                if (!input || input->type != Type::MlTensor)
                    return bad("Supply the ML input tensor named " + binding.name + ".", args[1]->span);
                if (input->schema && input->schema->ml &&
                    (!mlFloating(*input->schema->ml) ||
                     !mlModelSameShape(*binding.schema->ml, *input->schema->ml) ||
                     !mlCompatibleEntry(*binding.schema->ml, *input->schema->ml)))
                    return bad("The tensor for input " + binding.name + " does not match its checked shape, dtype or algebra.", args[1]->span);
            }
            if (args[1]->schema->fields.size() != expectedInputs)
                return bad("Too many named input tensors for this model.", args[1]->span);
        }
        if (!fitting) {
            value->schema = mlValueSchema(std::move(output));
            return Type::MlTensor;
        }
        const auto target = mlModelTensor(args[2], false);
        if (!target) return bad("Training targets require a real or algebra floating ML tensor.", args[2]->span);
        const auto* configuredLoss = n == 4 ? mlField(args[3]->schema, "loss") : nullptr;
        if (configuredLoss && configuredLoss->type != Type::Function && configuredLoss->type != Type::String)
            return bad("Choose a built-in loss name or pass a custom loss function.", args[3]->span);
        if (!configuredLoss || configuredLoss->type == Type::String) {
            const auto option = n == 4 ? mlOptionExpression(args[3], "loss") : ExprPtr{};
            if (option && option->kind == ExprKind::StringLiteral) {
                if (option->text != "mse" && option->text != "bce_logits" && option->text != "coordinate_mse")
                    return bad("Choose mse, bce_logits or coordinate_mse, or supply a custom loss function.", option->span);
                if (option->text != "coordinate_mse" && (!mlTrainableFloat(output) || !mlTrainableFloat(*target)))
                    return bad("Choose loss=\"coordinate_mse\" for algebra-valued predictions and targets.", option->span);
            }
            if (!mlModelSameShape(output, *target) || !mlCompatibleEntry(output, *target))
                return bad("Built-in ML losses require identical prediction and target shapes, dtypes and algebras.", args[2]->span);
        } else if (const auto expr = mlOptionExpression(args[3], "loss")) {
            const auto loss = mlFullCallable(expr);
            if (!loss || !mlModelSignature(*loss) || loss->parameters.size() != 2)
                return bad("Custom loss requires a checked function of (mltensor predictions, mltensor targets).", expr->span);
            MlGraphCheck graph;
            const auto checked = mlGraphFunction(*loss, {output, *target}, graph, expr->span);
            if (!checked) return Type::Invalid;
            if (!mlTrainableFloat(*checked) || (checked->dimensions && !checked->dimensions->empty()))
                return bad("Custom loss must return a rank-zero real ML tensor.", expr->span);
        }
        return record({{"model", Type::MlModel, model}, {"final_loss", Type::Real, {}}, {"validation_loss", Type::Real, {}},
            {"steps", Type::Integer, {}}, {"epochs", Type::Integer, {}}, {"checkpoint", Type::String, {}},
            {"training_metrics", Type::Record, mlMetricsSchema()}, {"validation_metrics", Type::Record, mlMetricsSchema()}});
    }
