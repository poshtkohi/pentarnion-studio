    static bool exceptionControlFailure(std::string_view code) {
        return code=="R1005" || code=="R1006" || code=="R1009" || code=="R1010" ||
               code=="R1999" || code=="R2703" || code=="R2740";
    }

    static RecordValue errorValue(std::string code, std::string message, std::string source = {},
                                  I line = 0, I column = 0) {
        auto record = std::make_shared<RecordData>();
        record->errorValue = true;
        record->fields = {{"code",std::move(code)},{"message",std::move(message)},{"source",std::move(source)},
                          {"line",line},{"column",column}};
        return record;
    }

    Value evaluateErrorConstructor(const Expr& expression, std::size_t depth) {
        const auto codeValue = evaluate(*expression.children.at(0),depth+1);
        const auto messageValue = evaluate(*expression.children.at(1),depth+1);
        const auto* code = std::get_if<std::string>(&codeValue);
        const auto* message = std::get_if<std::string>(&messageValue);
        if (!code || !message || code->empty() || code->find('\0')!=std::string::npos ||
            message->find('\0')!=std::string::npos || exceptionControlFailure(*code))
            fail("R2870","Use a nonempty application error code and text without NUL characters. Studio control codes are reserved.",expression.span);
        return errorValue(*code,*message);
    }

    static RecordValue caughtErrorValue(const Failure& failure, const language::Statement& statement) {
        SourceSpan span = failure.span;
        const auto& origin = statement.exceptionOrigin;
        const std::string* source = origin ? origin->source.get() : nullptr;
        std::string identity = origin ? origin->identity : std::string{};
        for (const auto& frame : failure.frames) {
            if (!frame.source) continue;
            identity = frame.sourceIdentity;
            source = frame.source.get();
            span = frame.span;
            break;
        }
        if (!source || span.offset > source->size())
            return errorValue(failure.code,failure.caughtMessage(),std::move(identity));
        const auto location = language::sourceLocation(*source,span.offset);
        return errorValue(failure.code,failure.caughtMessage(),std::move(identity),
                          static_cast<I>(location.line),static_cast<I>(location.column));
    }

    void runTryCatch(const language::Statement& statement) {
        std::optional<Failure> raised;
        try {
            runBlock(statement.body);
        } catch (const Failure& failure) {
            if (exceptionControlFailure(failure.code)) throw;
            raised.emplace(failure);
        }
        if (!raised) return;

        // Run the language handler outside the C++ catch so failures it raises
        // do not acquire the handled exception's frames implicitly.
        tick(statement.nameSpan);
        if (!variables_.contains(statement.name) && variables_.size() >= options_.maxWorkspaceVariables)
            fail("R1005","The catch binding exceeds the workspace variable limit.",statement.nameSpan);
        auto value = caughtErrorValue(*raised,statement);
        checkFoundationWorkspace(statement.name,value,statement.nameSpan);
        struct Scope {
            Evaluator& owner;
            const std::string& name;
            Environment::node_type previous;
            const Failure* active;
            ~Scope() {
                owner.activeLanguageFailure_=active;
                owner.variables_.erase(name);
                if (previous) owner.variables_.insert(std::move(previous));
            }
        } scope{*this,statement.name,variables_.extract(statement.name),activeLanguageFailure_};
        activeLanguageFailure_ = &*raised;
        variables_.emplace(statement.name,std::move(value));
        runBlock(statement.alternative);
    }

    [[noreturn]] void runThrow(const language::Statement& statement) {
        if (!statement.expression) {
            if (!activeLanguageFailure_)
                fail("R2870","Bare throw requires an active catch block.",statement.span);
            throw *activeLanguageFailure_;
        }
        const auto value = evaluate(*statement.expression);
        if (valueType(value) != Type::Error)
            fail("R2870","throw requires a checked error value.",statement.span);
        const auto& fields = std::get<RecordValue>(value)->fields;
        throw Failure(std::get<std::string>(fields.at("code")),std::get<std::string>(fields.at("message")),statement.span);
    }
