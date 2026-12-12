    static std::shared_ptr<const ValueSchema> oopSchema(const std::shared_ptr<const ObjectClass>& type,
                                                        bool declaration = false) {
        auto schema = std::make_shared<ValueSchema>();
        schema->objectClass = type;
        schema->objectTypeName = declaration;
        schema->objectValue = !declaration;
        return schema;
    }

    std::shared_ptr<const ObjectClass> oopType(std::string_view name) const {
        if (m_options.languageVersion != "0.2") return {};
        const auto binding = m_bindings.find(std::string(name));
        if (binding == m_bindings.end() || !binding->second.schema || !binding->second.schema->objectTypeName)
            return {};
        return binding->second.schema->objectClass.lock();
    }

    bool oopAccessible(ObjectAccess access, const std::shared_ptr<const ObjectClass>& owner) const {
        return access == ObjectAccess::Public || m_objectScope == owner ||
            (access == ObjectAccess::Protected && objectIsA(m_objectScope, owner));
    }

    bool oopValueMatches(const ExprPtr& value, Type type, const std::shared_ptr<const ValueSchema>& schema) {
        return assignable(value, value->type, type) && compatibleSchema(schema, value->schema);
    }

    bool oopArguments(const ExprPtr& value, const FunctionDefinition& function, std::size_t offset) {
        if (hasNamedArguments(value)) {
            add("E2850", "Use positional constructor and method arguments.", value->span);
            return false;
        }
        if (value->children.size() != function.parameters.size()) {
            add("E2850", "Argument count differs from the declared constructor or method.", value->span);
            return false;
        }
        bool valid = true;
        for (std::size_t n = offset; n < function.parameters.size(); ++n) {
            if (oopValueMatches(value->children[n], function.parameters[n].type, function.parameters[n].schema)) continue;
            add("E2850", "Argument does not match the declared constructor or method parameter.", value->children[n]->span);
            valid = false;
        }
        return valid;
    }

    Type oopBindMethod(const ExprPtr& value, const std::shared_ptr<const ObjectClass>& view,
                       const ObjectMethod& method, std::string spelling, bool staticCall = false,
                       bool qualifiedBase = false) {
        value->kind = ExprKind::ObjectMethodCall;
        value->text = std::move(spelling);
        value->objectClass = view;
        value->objectStatic = staticCall;
        value->objectDirect = qualifiedBase;
        value->schema = method.function->resultSchema;
        value->function = value->schema ? value->schema->function : nullptr;
        return method.function->result;
    }

    static std::optional<std::string> oopOperatorKey(std::string_view token, bool unary) {
        if (token == "~") token = "!";
        if (token == "~=") token = "!=";
        if (unary) {
            if (token == "+" || token == "-" || token == "!") return "operator unary " + std::string(token);
            return {};
        }
        static constexpr std::array<std::string_view,15> binary{
            "+", "-", "*", "/", "\\", "^", ".*", "./", ".^", "==", "!=", "<", "<=", ">", ">="};
        if (std::find(binary.begin(),binary.end(),token) == binary.end()) return {};
        return "operator binary " + std::string(token);
    }

    static bool oopBooleanOperator(std::string_view token) {
        return token == "!" || token == "~" || token == "==" || token == "!=" || token == "~=" ||
               token == "<" || token == "<=" || token == ">" || token == ">=";
    }

    std::optional<Type> oopCheckOperator(const ExprPtr& value) {
        const bool unary = value->kind == ExprKind::Unary;
        const auto& receiver = value->children.front()->schema;
        if (!receiver || !receiver->objectValue) {
            if (unary) return {};
            const auto& argument = value->children.back()->schema;
            if (!argument || !argument->objectValue || !oopOperatorKey(value->text, false)) return {};
            add("E2850", "A class overload must be declared by the left operand.", value->operatorSpan);
            return Type::Invalid;
        }
        const auto view = receiver->objectClass.lock();
        auto spelling = oopOperatorKey(value->text, unary);
        const auto method = spelling ? objectMethod(view, *spelling).second : nullptr;
        if (!method || !view || method->isStatic || method->access != ObjectAccess::Public) {
            const auto description = unary ? "unary " : "binary ";
            add("E2850", "No public " + std::string(description) + "operator '" + value->text +
                "' is declared by " + (view ? view->name : "this class") + ".", value->operatorSpan);
            return Type::Invalid;
        }
        if (!oopArguments(value, *method->function, 1)) return Type::Invalid;
        return oopBindMethod(value, view, *method, std::move(*spelling));
    }

    Type oopCheckFactory(const ExprPtr& value, const std::shared_ptr<const ObjectClass>& type) {
        if (type->isInterface || (type->isAbstract && !value->objectDirect) || !type->constructor) {
            add("E2850", "Only concrete classes with a constructor can be instantiated.", value->span);
            return Type::Invalid;
        }
        if (!oopArguments(value, *type->constructor, 0)) return Type::Invalid;
        value->kind = ExprKind::ObjectFactoryCall;
        value->objectClass = type;
        value->schema = oopSchema(type);
        return Type::Record;
    }

    std::optional<Type> oopCheckMember(const ExprPtr& value) {
        const auto& schema = value->children.front()->schema;
        if (!schema || !schema->objectValue) return {};
        const auto view = schema->objectClass.lock();
        const auto [owner, property] = objectField(view, value->text);
        if (!property || !oopAccessible(property->access, owner)) {
            add("E2850", "Unknown or inaccessible object property: " + value->text, value->span);
            return Type::Invalid;
        }
        value->objectClass = view;
        value->schema = property->member.schema;
        value->function = value->schema ? value->schema->function : nullptr;
        return property->member.type;
    }

    std::optional<Type> oopCheckMethodCall(const ExprPtr& value) {
        const auto member = value->children.front();
        if (member->kind != ExprKind::Member) return {};
        auto receiver = member->children.front();
        const bool namedReceiver = receiver->kind == ExprKind::Reference;
        const bool qualifiedBase = namedReceiver && receiver->text == "super" && m_objectScope;
        auto view = namedReceiver ? oopType(receiver->text) : nullptr;
        const bool staticCall = static_cast<bool>(view);
        if (qualifiedBase) {
            view = m_objectScope->base;
            if (!view || !m_bindings.contains("this")) {
                add("E2850", "super.method is available only in an instance method of a derived class.", value->span);
                return Type::Invalid;
            }
            receiver = node(ExprKind::Reference, receiver->span, "this");
            check(receiver);
        } else if (!staticCall) {
            if (namedReceiver) {
                const auto found = m_bindings.find(receiver->text);
                if (found == m_bindings.end() || !found->second.schema || !found->second.schema->objectValue) return {};
            }
            check(receiver, true);
            if (!receiver->schema || !receiver->schema->objectValue) return {};
            view = receiver->schema->objectClass.lock();
        }
        const auto [owner, method] = objectMethod(view, member->text);
        // A public property can itself be a callable or an indexable array.
        if (!method && !staticCall && !qualifiedBase && objectField(view, member->text).second) return {};
        if (!method || method->isStatic != staticCall || !oopAccessible(method->access, owner) ||
            (qualifiedBase && method->isAbstract)) {
            add("E2850", "Unknown or inaccessible method for this receiver: " + member->text, value->span);
            return Type::Invalid;
        }
        if (staticCall) value->children.erase(value->children.begin());
        else value->children.front() = receiver;
        const std::size_t first = staticCall ? 0 : 1;
        for (std::size_t n = first; n < value->children.size(); ++n) check(value->children[n], true);
        if (!oopArguments(value, *method->function, first)) return Type::Invalid;
        return oopBindMethod(value, view, *method, member->text, staticCall, qualifiedBase);
    }

    Statement oopDeclaration() {
        const auto start = advance();
        const auto type = oopType(text(start));
        const auto identifier = name();
        Statement result;
        result.kind = StatementKind::Declaration;
        result.name = text(identifier);
        result.nameSpan = identifier.span;
        result.declaredType = Type::Record;
        result.declaredSchema = oopSchema(type);
        if (protectedName(identifier) || m_bindings.contains(result.name))
            add("E2850", "An object needs a new unprotected variable name.", identifier.span);
        expect("=");
        result.expression = initializer();
        const auto actual = check(result.expression, false, false, false, Type::Record);
        const bool valid = actual != Type::Invalid && oopValueMatches(result.expression, Type::Record, result.declaredSchema);
        if (actual != Type::Invalid && !valid)
            add("E2850", "Value does not implement declared type " + type->name + ".", result.expression->span);
        if (valid && !protectedName(identifier) && m_bindings.emplace(result.name,
                Binding{Type::Record, identifier.span, {}, {}, result.declaredSchema}).second)
            m_result.symbols.push_back({result.name, Type::Record, identifier.span, {}, {}, result.declaredSchema});
        result.span = terminate(start.span, result.expression->span);
        return result;
    }

    Statement oopFieldAssignment(const ExprPtr& target) {
        const auto type = check(target);
        if (target->children.front()->type==Type::Error)
            add("E2870", "Error fields are immutable.", target->span);
        else if (target->objectClass.expired() && type != Type::Invalid)
            add("E2850", "A member assignment requires an accessible property of a value class.", target->span);
        expect("=");
        auto value = initializer();
        check(value, true, false, false, type);
        if (type != Type::Invalid && !oopValueMatches(value, type, target->schema))
            add("E2850", "Replacement value does not match the declared property type.", value->span);
        if (containsScopedResource(value->type, value->schema))
            add("E2850", "A scoped resource cannot be stored in an object.", value->span);
        Statement result;
        result.kind = StatementKind::ObjectFieldAssignment;
        result.name = target->children.front()->text;
        result.text = target->text;
        result.nameSpan = target->span;
        result.declaredType = type;
        result.declaredSchema = target->schema;
        result.objectOwner = target->objectClass;
        result.expression = std::move(value);
        result.span = terminate(target->span, result.expression->span);
        return result;
    }

    struct OopModifiers {
        ObjectAccess access = ObjectAccess::Public;
        bool isStatic = false;
        bool isVirtual = false;
        bool isAbstract = false;
        bool isOverride = false;
        bool isFinal = false;
    };

    OopModifiers oopModifiers() {
        OopModifiers modifiers;
        bool access = false;
        for (;;) {
            const auto key = text(current());
            if (key == "public" || key == "private" || key == "protected") {
                if (access) add("E2850", "An object member has only one access modifier.", current().span);
                access = true;
                modifiers.access = key == "public" ? ObjectAccess::Public :
                    key == "private" ? ObjectAccess::Private : ObjectAccess::Protected;
            } else {
                bool* flag = nullptr;
                if (key == "static") flag = &modifiers.isStatic;
                if (key == "virtual") flag = &modifiers.isVirtual;
                if (key == "abstract") flag = &modifiers.isAbstract;
                if (key == "override") flag = &modifiers.isOverride;
                if (key == "final") flag = &modifiers.isFinal;
                if (!flag) return modifiers;
                if (*flag) add("E2850", "Repeated object member modifier.", current().span);
                *flag = true;
            }
            advance();
        }
    }

    void oopParameters(FunctionDefinition& function) {
        expect("(");
        std::unordered_set<std::string> names;
        if (!is(")")) do {
            const auto type = declaredTypeName();
            const auto schema = m_lastDeclaredSchema;
            const auto identifier = name();
            const std::string spelling(text(identifier));
            if (type == Type::Void || liveTaskType(type) || protectedName(identifier) ||
                spelling == "this" || spelling == "super" || !names.insert(spelling).second)
                add("E2850", "An object parameter needs a distinct data name and type.", identifier.span);
            function.parameters.push_back({spelling, type, identifier.span, schema});
            function.parameterSchemas.push_back(schema);
            if (function.parameters.size() > 64) resource("A method or constructor accepts up to 64 parameters.", identifier.span);
        } while (match(","));
        expect(")");
    }

    void oopSkipBody() {
        expect("{");
        std::size_t depth = 1;
        while (depth && !atEnd()) {
            cancelled();
            if (is("{") && ++depth > m_depthLimit) resource("Object body nesting exceeds the configured limit.", current().span);
            if (is("}")) --depth;
            advance();
        }
        if (depth) syntax("E2850", "Expected the end of the object body.", current().span);
    }

    bool oopSameSchema(const std::shared_ptr<const ValueSchema>& a,
                       const std::shared_ptr<const ValueSchema>& b) const {
        if (a && b && a->shape != b->shape) return false;
        return compatibleSchema(a, b) && compatibleSchema(b, a);
    }

    bool oopSameSignature(const ObjectMethod& a, const ObjectMethod& b) const {
        if (a.isStatic != b.isStatic) return false;
        const auto& left = *a.function;
        const auto& right = *b.function;
        if (left.result != right.result || !oopSameSchema(left.resultSchema, right.resultSchema) ||
            left.parameters.size() != right.parameters.size()) return false;
        for (std::size_t n = a.isStatic ? 0 : 1; n < left.parameters.size(); ++n)
            if (left.parameters[n].type != right.parameters[n].type ||
                !oopSameSchema(left.parameters[n].schema, right.parameters[n].schema)) return false;
        return true;
    }

    static std::string oopMethodLabel(const std::string& spelling, const ObjectMethod& method) {
        return method.operatorToken.empty() ? spelling : "operator" + method.operatorToken;
    }

    void oopVerifyClass(const std::shared_ptr<const ObjectClass>& type, SourceSpan span) {
        if (type->isInterface) return;
        if (!type->isAbstract) {
            for (auto declared = type; declared; declared = declared->base) {
                for (const auto& [spelling, method] : declared->methods) {
                    if (!method.isAbstract || !objectMethod(type, spelling).second->isAbstract) continue;
                    add("E2850", "Concrete class must implement abstract method " + oopMethodLabel(spelling, method) + ".", span);
                }
            }
        }
        std::map<std::string, const ObjectMethod*> required;
        for (auto declared = type; declared; declared = declared->base) {
            for (const auto& contract : declared->interfaces) {
                for (const auto& [spelling, requirement] : contract->methods) {
                    const auto [existing, added] = required.emplace(spelling, &requirement);
                    if (!added) {
                        if (!oopSameSignature(*existing->second, requirement))
                            add("E2850", "Interfaces require different signatures for " +
                                oopMethodLabel(spelling, requirement) + ".", span);
                        continue;
                    }
                    const auto implementation = objectMethod(type, spelling).second;
                    if (!implementation && type->isAbstract) continue;
                    if (!implementation || implementation->access != ObjectAccess::Public ||
                        (!type->isAbstract && implementation->isAbstract) ||
                        !oopSameSignature(*implementation, requirement))
                        add("E2850", "Class must provide public interface method " + contract->name + "." +
                            oopMethodLabel(spelling, requirement) + " with the declared signature.", span);
                }
            }
        }
    }

    struct OopDefinitionBody {
        std::shared_ptr<FunctionDefinition> function;
        std::size_t index;
        bool constructor = false;
    };

    void oopInitializers(const std::shared_ptr<const ObjectClass>& type, FunctionDefinition& function) {
        std::vector<ExprPtr> parts;
        std::vector<std::string> labels;
        std::unordered_set<std::string> fields;
        const auto appendBase = [&](std::vector<ExprPtr> args, SourceSpan span) {
            if (!type->base) {
                add("E2850", "A root class has no super constructor.", span);
                return;
            }
            auto base = node(ExprKind::ObjectFactoryCall, span, type->base->name, std::move(args));
            base->objectDirect = true;
            base->type = oopCheckFactory(base, type->base);
            parts.push_back(std::move(base));
            labels.emplace_back();
        };
        bool hasBase = false;
        if (match(":")) do {
            const auto field = name();
            const std::string spelling(text(field));
            expect("(");
            std::vector<ExprPtr> args;
            if (!is(")")) do {
                auto argument = expression();
                check(argument, true);
                args.push_back(std::move(argument));
            } while (match(","));
            const auto close = expect(")");
            if (spelling == "super") {
                if (hasBase || !labels.empty())
                    add("E2850", "The super initializer must appear first and only once.", field.span);
                else appendBase(std::move(args), cover(field.span, close.span));
                hasBase = true;
                continue;
            }
            const auto found = type->fields.find(spelling);
            if (found == type->fields.end() || !fields.insert(spelling).second || args.size() != 1) {
                add("E2850", "Initialize each own property once with one value: " + spelling + ".", field.span);
                continue;
            }
            const auto& schema = found->second.member;
            if (!oopValueMatches(args.front(), schema.type, schema.schema) ||
                containsScopedResource(args.front()->type, args.front()->schema))
                add("E2850", "Initializer does not match the property type: " + spelling + ".", args.front()->span);
            parts.push_back(std::move(args.front()));
            labels.push_back(spelling);
        } while (match(","));

        if (type->base && !hasBase) {
            if (!type->base->constructor || !type->base->constructor->parameters.empty())
                add("E2850", "Call the base constructor explicitly with super(...).", function.span);
            else {
                const auto fieldParts = std::move(parts);
                const auto fieldLabels = std::move(labels);
                appendBase({}, function.span);
                parts.insert(parts.end(), fieldParts.begin(), fieldParts.end());
                labels.insert(labels.end(), fieldLabels.begin(), fieldLabels.end());
            }
        }
        for (const auto& [spelling, field] : type->fields) {
            if (!fields.contains(spelling)) add("E2850", "Constructor must initialize property " + spelling + ".", function.span);
        }

        if (is("{")) function.body = block();
        auto object = node(ExprKind::ObjectConstruct, function.span, type->name, std::move(parts));
        object->schema = oopSchema(type);
        object->objectClass = type;
        object->argumentNames = std::move(labels);
        object->type = Type::Record;
        Statement returned;
        returned.kind = StatementKind::Return;
        returned.expression = std::move(object);
        returned.span = function.span;
        function.body.push_back(std::move(returned));
    }

    void oopCheckBody(const std::shared_ptr<const ObjectClass>& type, const OopDefinitionBody& body) {
        auto& function = *body.function;
        struct Scope {
            Frontend& f;
            decltype(m_bindings) bindings;
            std::size_t symbolCount, index, loopDepth;
            Type returnType;
            std::vector<Type> returnTypes;
            std::shared_ptr<const ValueSchema> returnSchema;
            std::shared_ptr<const ObjectClass> objectScope;
            bool objectInitializer;
            ~Scope() {
                f.m_bindings = std::move(bindings);
                f.m_result.symbols.resize(symbolCount);
                f.m_index = index;
                f.m_loopDepth = loopDepth;
                f.m_returnType = returnType;
                f.m_returnTypes = std::move(returnTypes);
                f.m_returnSchema = std::move(returnSchema);
                f.m_objectScope = std::move(objectScope);
                f.m_objectInitializer = objectInitializer;
                --f.m_functionDepth;
            }
        } scope{*this, std::move(m_bindings), m_result.symbols.size(), m_index, m_loopDepth, m_returnType,
            std::move(m_returnTypes), m_returnSchema, m_objectScope, m_objectInitializer};
        m_bindings.clear();
        for (const auto& [spelling, entry] : scope.bindings)
            if (entry.type == Type::Function || entry.type == Type::Algebra || entry.type == Type::OdeModel ||
                (entry.schema && (entry.schema->objectTypeName || entry.schema->extensionNamespace))) m_bindings.emplace(spelling, entry);
        for (const auto& parameter : function.parameters)
            m_bindings.insert_or_assign(parameter.name, Binding{parameter.type, parameter.span, {},
                parameter.schema ? parameter.schema->function : nullptr, parameter.schema});
        ++m_functionDepth;
        m_loopDepth = 0;
        m_returnType = function.result;
        m_returnTypes.clear();
        m_returnSchema = function.resultSchema;
        m_objectScope = type;
        m_objectInitializer = body.constructor;
        m_index = body.index;
        if (body.constructor) oopInitializers(type, function);
        else function.body = block();
    }

    Statement oopDefinition() {
        const auto start = current();
        if (m_blockDepth || m_functionDepth)
            syntax("E2850", "Define classes and interfaces at file or command scope.", start.span);
        auto type = std::make_shared<ObjectClass>();
        type->isAbstract = match("abstract");
        type->isFinal = match("final");
        type->isInterface = match("interface");
        if (!type->isInterface) expect("class");
        else type->isAbstract = true;
        const auto id = name();
        type->name = text(id);
        if (protectedName(id) || type->name == "this" || type->name == "super" || m_bindings.contains(type->name))
            syntax("E2850", "Define a new unprotected class or interface name.", id.span);
        type->origin = sourceOrigin();

        if (match("extends")) {
            const auto base = name();
            type->base = oopType(text(base));
            if (!type->base || type->base->isInterface || type->base->isFinal || type->isInterface)
                syntax("E2850", "A class may extend one previously declared class that allows inheritance.", base.span);
            std::size_t depth = 1;
            for (auto parent = type->base; parent; parent = parent->base)
                if (++depth > 32) resource("Class inheritance is limited to 32 levels.", base.span);
        }
        if (match("implements")) do {
            const auto contract = name();
            const auto named = oopType(text(contract));
            if (type->isInterface || !named || !named->isInterface || objectIsA(type, named))
                syntax("E2850", "List previously declared, distinct interfaces after implements.", contract.span);
            type->interfaces.push_back(named);
            if (type->interfaces.size() > 32) resource("A class can declare up to 32 interfaces.", contract.span);
        } while (match(","));

        auto schema = oopSchema(type, true);
        m_bindings.emplace(type->name, Binding{Type::Record, id.span, {}, {}, schema});
        struct DeclarationGuard {
            decltype(m_bindings)& bindings;
            const std::string& name;
            bool complete = false;
            ~DeclarationGuard() { if (!complete) bindings.erase(name); }
        } guard{m_bindings, type->name};

        std::vector<OopDefinitionBody> bodies;
        expect("{");
        while (!is("}") && !atEnd()) {
            cancelled();
            if (match(";")) continue;
            if (type->methods.size() + type->fields.size() >= 128)
                resource("A class or interface can declare up to 128 members.", current().span);
            const auto prefix = current();
            const auto flags = oopModifiers();
            if (match("constructor")) {
                if (type->isInterface || type->constructor || flags.access != ObjectAccess::Public || flags.isStatic ||
                    flags.isVirtual || flags.isAbstract || flags.isOverride || flags.isFinal)
                    syntax("E2850", "Define at most one public constructor per class.", prefix.span);
                auto ctor = std::make_shared<FunctionDefinition>();
                ctor->name = type->name + ".constructor";
                ctor->origin = type->origin;
                ctor->result = Type::Record;
                ctor->resultSchema = oopSchema(type);
                oopParameters(*ctor);
                const auto begin = m_index;
                if (match(":")) {
                    while (!is("{") && !is("}") && !atEnd()) {
                        cancelled();
                        advance();
                    }
                }
                oopSkipBody();
                ctor->span = cover(prefix.span, m_tokens[m_index - 1].span);
                type->constructor = ctor;
                bodies.push_back({std::move(ctor), begin, true});
                continue;
            }

            const bool explicitFunction = match("function");
            const auto memberType = declaredTypeName();
            const auto memberSchema = m_lastDeclaredSchema;
            const auto member = name();
            // The word remains a regular identifier unless followed by an operator symbol here.
            const auto symbol = text(member) == "operator" && current().kind == TokenKind::Operator
                ? std::optional<Token>{advance()} : std::nullopt;
            const auto memberSpan = symbol ? cover(member.span, symbol->span) : member.span;
            std::string spelling(text(member));
            const auto label = symbol ? "operator" + std::string(text(*symbol)) : spelling;
            const auto checkMemberName = [&] {
                if (spelling == "this" || spelling == "super" || type->fields.contains(spelling) ||
                    type->methods.contains(spelling) || objectField(type->base, spelling).second)
                    syntax("E2850", "Object member name is reserved or already declared: " + label + ".", memberSpan);
            };
            if (!symbol) checkMemberName();
            if (!is("(")) {
                if (symbol) syntax("E2850", "An operator declaration requires a method signature.", memberSpan);
                if (explicitFunction || type->isInterface || objectMethod(type->base, spelling).second ||
                    memberType == Type::Void || liveTaskType(memberType) ||
                    flags.isStatic || flags.isVirtual || flags.isAbstract || flags.isOverride || flags.isFinal)
                    syntax("E2850", "Use a typed instance property followed by a semicolon, or declare a method.", member.span);
                expect(";");
                type->fields.emplace(spelling, ObjectField{{spelling, memberType, memberSchema}, flags.access});
                continue;
            }

            auto method = std::make_shared<FunctionDefinition>();
            method->origin = type->origin;
            method->name = type->name + "." + label;
            method->result = memberType;
            method->resultSchema = memberSchema;
            if (!flags.isStatic) {
                const auto self = oopSchema(type);
                method->parameters.push_back({"this", Type::Record, memberSpan, self});
                method->parameterSchemas.push_back(self);
            }
            oopParameters(*method);
            if (symbol) {
                const auto token = text(*symbol);
                const auto unary = oopOperatorKey(token, true);
                const auto binary = oopOperatorKey(token, false);
                if (!unary && !binary)
                    syntax("E2850", "This operator cannot be overloaded.", symbol->span);
                const auto count = method->parameters.size() - (flags.isStatic ? 0 : 1);
                const auto& key = count == 0 ? unary : binary;
                if (count > 1 || !key)
                    syntax("E2850", "Use no explicit parameters for a unary operator or one for a binary operator.", memberSpan);
                spelling = *key;
                checkMemberName();
                if (flags.isStatic || flags.access != ObjectAccess::Public)
                    add("E2850", "An overloaded operator must be a public instance method.", memberSpan);
                if (oopBooleanOperator(token) && memberType != Type::Boolean)
                    add("E2850", "Comparison and logical negation operators must return boolean.", memberSpan);
                else if (memberType == Type::Void || liveTaskType(memberType))
                    add("E2850", "An overloaded operator must return a data value.", memberSpan);
            }
            const auto inherited = objectMethod(type->base, spelling).second;
            const bool abstract = flags.isAbstract || type->isInterface;
            const bool virtualMethod = flags.isVirtual || flags.isOverride || abstract;
            const ObjectMethod entry{method, flags.access, flags.isStatic, virtualMethod, abstract, flags.isFinal,
                                     symbol ? std::string(text(*symbol)) : std::string{}};
            if ((flags.isStatic || flags.access == ObjectAccess::Private) && virtualMethod)
                add("E2850", "Only public or protected instance methods can be virtual.", memberSpan);
            if (type->isInterface && flags.access != ObjectAccess::Public)
                add("E2850", "Interface methods are public instance requirements.", memberSpan);
            if ((flags.isFinal && (!virtualMethod || abstract)) || (abstract && !type->isAbstract))
                add("E2850", "An abstract signature requires an abstract class; final applies to implemented virtual methods.", memberSpan);
            if (flags.isOverride && (!inherited || !inherited->isVirtual || inherited->isFinal ||
                (inherited->access == ObjectAccess::Public && flags.access != ObjectAccess::Public) ||
                !oopSameSignature(entry, *inherited)))
                add("E2850", "override requires an inherited non-final virtual method of the same signature and permitted access.", memberSpan);
            if (inherited && !flags.isOverride)
                add("E2850", "An inherited method cannot be redefined without a valid explicit override.", memberSpan);
            if (abstract) {
                if (!is(";")) syntax("E2850", "An abstract or interface method ends with a semicolon.", current().span);
                advance();
            } else {
                const auto begin = m_index;
                if (!is("{")) syntax("E2850", "A concrete method requires a body.", current().span);
                oopSkipBody();
                bodies.push_back({method, begin});
            }
            method->span = cover(prefix.span, m_tokens[m_index - 1].span);
            type->methods.emplace(spelling, entry);
        }

        const auto endIndex = m_index;
        const auto end = expect("}");
        if (!type->isInterface && !type->constructor) {
            auto ctor = std::make_shared<FunctionDefinition>();
            ctor->name = type->name + ".constructor";
            ctor->origin = type->origin;
            ctor->result = Type::Record;
            ctor->resultSchema = oopSchema(type);
            ctor->span = id.span;
            type->constructor = ctor;
            bodies.push_back({std::move(ctor), endIndex, true});
        }
        std::size_t properties = 0;
        for (auto declared = std::shared_ptr<const ObjectClass>(type); declared; declared = declared->base)
            properties += declared->fields.size();
        if (properties > 128) add("E2850", "An object can hold up to 128 properties including inherited properties.", id.span);
        oopVerifyClass(type, id.span);
        for (const auto& body : bodies) oopCheckBody(type, body);
        match(";");

        Statement result;
        result.kind = StatementKind::ObjectDefinition;
        result.name = type->name;
        result.nameSpan = id.span;
        result.declaredType = Type::Record;
        result.declaredSchema = schema;
        result.objectClass = type;
        result.span = cover(start.span, end.span);
        m_result.symbols.push_back({result.name, Type::Record, result.nameSpan, {}, {}, schema});
        guard.complete = true;
        return result;
    }
