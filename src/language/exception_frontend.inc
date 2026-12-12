    static std::shared_ptr<const ValueSchema> errorSchema() {
        static const auto schema = [] {
            auto descriptor = std::make_shared<ValueSchema>();
            descriptor->fields = {{"code",Type::String,{}},{"message",Type::String,{}},
                {"source",Type::String,{}},{"line",Type::Integer,{}},{"column",Type::Integer,{}}};
            return descriptor;
        }();
        return schema;
    }

    Type checkErrorConstructor(const ExprPtr& value) {
        if (hasNamedArguments(value)) {
            add("E2870","Use positional error(code, message) arguments.",value->span);
            return Type::Invalid;
        }
        for (const auto& argument : value->children) {
            if (argument->type == Type::Invalid) return Type::Invalid;
            if (argument->type != Type::String) {
                add("E2870","An error code and message must be strings.",argument->span);
                return Type::Invalid;
            }
        }
        value->kind = ExprKind::ErrorConstruct;
        value->schema = errorSchema();
        return Type::Error;
    }

    Statement tryCatchStatement() {
        const auto start = expect("try");
        Statement result;
        result.kind = StatementKind::TryCatch;
        result.body = block();
        expect("catch");
        expect("(");
        expect("error");
        const auto handlerName = name();
        result.name = text(handlerName);
        result.nameSpan = handlerName.span;
        expect(")");
        if (protectedName(handlerName))
            add("E2870","The catch binding needs an unprotected name.",handlerName.span);

        struct Scope {
            Frontend& owner;
            const std::string& name;
            decltype(m_bindings)::node_type previous;
            ~Scope() {
                owner.m_bindings.erase(name);
                if (previous) owner.m_bindings.insert(std::move(previous));
                --owner.m_exceptionDepth;
            }
        } scope{*this,result.name,m_bindings.extract(result.name)};
        ++m_exceptionDepth;
        m_bindings.emplace(result.name,Binding{Type::Error,handlerName.span,{},{},errorSchema()});
        result.alternative = block();
        result.exceptionOrigin = sourceOrigin();
        result.span = cover(start.span,m_tokens[m_index - 1].span);
        match(";");
        return result;
    }

    bool throwStatementAhead() const {
        if (!is("throw")) return false;
        const auto next = text(peek());
        if (next == ";") return m_exceptionDepth || !m_bindings.contains("throw");
        if (next == "(") return !m_bindings.contains("throw");
        return nameToken(peek()) || peek().kind == TokenKind::String ||
               peek().kind == TokenKind::Integer || peek().kind == TokenKind::Real;
    }

    Statement throwStatement() {
        const auto start = expect("throw");
        Statement result;
        result.kind = StatementKind::Throw;
        if (!is(";")) {
            result.expression = expression();
            const auto type = check(result.expression,true,false,false,Type::Error);
            if (type != Type::Error && type != Type::Invalid)
                add("E2870","throw requires an error value. Use error(code, message) to create one.",result.expression->span);
        } else if (!m_exceptionDepth) {
            add("E2870","Bare throw is available only inside a catch block.",start.span);
        }
        result.span = terminate(start.span,result.expression ? result.expression->span : start.span);
        return result;
    }
