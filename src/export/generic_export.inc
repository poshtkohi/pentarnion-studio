    // The checked AST supplies immutable tables by hash. Portable arithmetic
    // lowers one source operation at a time and leaves its operand tree intact.
    std::map<std::string, algebra::universal::DefinitionPtr> genericTables_;
    static bool genericElement(Type type) {
        return type == Type::Element || type == Type::ElementMatrix || type == Type::ElementSeries;
    }
    std::string generic(const std::string& operation, const std::vector<std::string>& values) const {
        std::string out = "penta_generic(" + q(operation);
        for (const auto& value : values) out += "," + value;
        return out + ")";
    }
    std::string genericTable(const std::shared_ptr<const ValueSchema>& schema, SourceSpan span) {
        if (!schema || !schema->algebra)
            unsupported("Portable algebra arithmetic requires a checked immutable multiplication table.", span);
        const auto& algebra = schema->algebra;
        if (!algebra->dimension() || algebra->dimension() > 64)
            unsupported("The portable algebra table dimension must lie in 1..64.", span);
        genericTables_.try_emplace(algebra->hash(), algebra);
        return "penta_generic_table(" + q(algebra->hash()) + ")";
    }
    std::shared_ptr<const ValueSchema> genericSchema(const Expr& value) const {
        if (value.schema && value.schema->algebra) return value.schema;
        for (const auto& child : value.children)
            if (child->schema && child->schema->algebra) return child->schema;
        return {};
    }
    std::string genericBinary(const Expr& value, std::string left, std::string right) {
        const auto lhs = value.children[0]->type;
        const auto rhs = value.children[1]->type;
        const std::string op = value.text == "~=" ? "!=" : value.text;
        const auto table = genericTable(genericSchema(value), value.span);
        if (lhs == Type::ElementSeries || rhs == Type::ElementSeries)
            unsupported("Use a coefficient or select an element before applying an algebra series operator.", value.span);
        if (lhs == Type::ElementMatrix || rhs == Type::ElementMatrix || matrix(lhs) || matrix(rhs)) {
            if (op != "+" && op != "-" && op != "*" && op != ".*" && op != "/" && op != "./" &&
                op != "^" && op != ".^" && op != "==" && op != "!=")
                unsupported("This algebra matrix operation has no checked portable adapter.", value.span);
            return generic("array_bin", {table,q(op),std::move(left),std::move(right),
                boolean(lhs == Type::ElementMatrix || matrix(lhs)), boolean(rhs == Type::ElementMatrix || matrix(rhs))});
        }
        if (op != "+" && op != "-" && op != "*" && op != "/" && op != "^" && op != "==" && op != "!=")
            unsupported("This algebra element operation has no checked portable adapter.", value.span);
        if (op == "/" && rhs == Type::Element)
            unsupported("Division by an algebra element requires a checked portable equation solver.", value.span);
        return generic("bin", {table,q(op),std::move(left),std::move(right)});
    }
    std::string genericDefinition(const ExprPtr& value) {
        if (value->kind == ExprKind::Reference)
            return genericTable(value->schema, value->span);
        return expression(value);
    }
    std::optional<std::string> genericCall(const Expr& value) {
        const auto& name = value.text;
        if (name == "builtin_algebra" || name == "import_algebra")
            return genericTable(value.schema, value.span);
        if (value.children.empty()) return {};
        const auto& first = value.children.front();
        if (name == "element" && first->type == Type::Algebra) {
            std::vector<std::string> coefficients;
            for (std::size_t i = 1; i < value.children.size(); ++i)
                coefficients.push_back(expression(value.children[i]));
            auto values = coefficients.size() == 1 ? coefficients.front() : list(coefficients);
            return generic("element", {genericDefinition(first),std::move(values)});
        }
        if (name == "algebra_basis" && first->type == Type::Algebra)
            return generic("basis", {genericDefinition(first),expression(value.children[1])});
        if (first->type == Type::Algebra)
            unsupported("This algebra definition operation has no checked portable adapter.", value.span);
        if (!genericElement(first->type)) return {};
        if (first->type == Type::ElementMatrix && (name == "size" || name == "numel" || name == "length"))
            return {};
        const auto table = genericTable(first->schema, first->span);
        if (name == "transpose" && first->type == Type::ElementMatrix)
            return generic("transpose", {table,expression(first),boolean(false),boolean(true)});
        if (first->type == Type::ElementSeries && name != "coeff")
            unsupported("Use coeff(series,index) or select a retained algebra element.", value.span);
        static const std::set<std::string> operations{
            "coeff","scalar","pure","algebra_coefficients","conj","norm2","algebra_norm",
            "commutator","associator","leftop","rightop","algebra_leftop","algebra_rightop",
            "sin","cos","exp","sinh","cosh",
        };
        if (!operations.contains(name))
            unsupported("This algebra operation has no checked portable adapter: " + name + ".", value.span);
        if ((name == "sin" || name == "cos" || name == "exp" || name == "sinh" || name == "cosh")
                && first->schema->algebra->builtinKind() != "quaternion")
            unsupported("This portable elementary calculus adapter requires Hamilton quaternions.", value.span);
        const bool array = first->type != Type::Element;
        if (array && (name == "algebra_coefficients" || name == "commutator" || name == "associator" ||
                      name == "leftop" || name == "rightop" || name == "algebra_leftop" || name == "algebra_rightop"))
            unsupported("This portable algebra operation requires scalar elements.", value.span);
        std::vector<std::string> args{table,q(name)};
        for (const auto& child : value.children) args.push_back(expression(child));
        return generic(array ? "apply_array" : "apply", args);
    }
    void finishGeneric() {
        if (genericTables_.empty()) return;
        std::ostringstream target;
        target.imbue(std::locale::classic());
        target << std::setprecision(std::numeric_limits<double>::max_digits10);
        auto vector = [&](const std::vector<double>& values) {
            target << (python() ? "(" : "[");
            for (std::size_t i = 0; i < values.size(); ++i) {
                if (i) target << (python() ? "," : " ");
                if (python() && i && i % 12 == 0) target << "\n";
                if (!python() && i && i % 12 == 0) target << "...\n";
                target << values[i];
            }
            if (python() && !values.empty()) target << ",";
            target << (python() ? ")" : "]");
        };
        if (python()) {
            target << pythonGeneric << "\n\n_TABLES = {\n";
            for (const auto& [identity, table] : genericTables_) {
                target << q(identity) << ": _Table(" << q(identity) << "," << q(table->builtinKind())
                       << "," << table->dimension() << ",(\n";
                for (const auto& term : table->terms())
                    target << "(" << term.left << "," << term.right << "," << term.output << ","
                           << term.coefficient << "),\n";
                target << "),";
                vector(table->unit()); target << ",";
                vector(table->conjugation()); target << ",";
                vector(table->metric()); target << "),\n";
            }
            target << "}\n";
            result_.files.push_back({"penta_generic.py",target.str()});
            return;
        }
        target << "function out = penta_generic_table(identity)\npersistent";
        for (std::size_t i = 0; i < genericTables_.size(); ++i) target << " t" << i;
        target << "\nswitch identity\n";
        std::size_t index = 0;
        for (const auto& [identity, table] : genericTables_) {
            const auto name = "t" + std::to_string(index++);
            const auto dimension = table->dimension();
            target << "case " << q(identity) << "\nif isempty(" << name << ")\n" << name
                   << " = struct('identity'," << q(identity) << ",'kind'," << q(table->builtinKind())
                   << ",'dimension'," << dimension << ",'terms',";
            if (table->terms().empty()) target << "zeros(0,4)";
            else {
                target << "[...\n";
                for (const auto& term : table->terms())
                    target << term.left << " " << term.right << " " << term.output << " "
                           << term.coefficient << ";\n";
                target << "]";
            }
            target << ",'unit',"; vector(table->unit());
            const auto matrix = [&](const std::vector<double>& values) {
                if (values.empty()) { target << "[]"; return; }
                target << "reshape(";
                vector(values);
                target << "," << dimension << "," << dimension << ").'";
            };
            target << ",'conjugation',"; matrix(table->conjugation());
            target << ",'metric',"; matrix(table->metric());
            target << ");\nend\nout = " << name << ";\n";
        }
        target << "otherwise\nerror('Unknown checked algebra table')\nend\nend\n";
        result_.files.push_back({"penta_generic.m",matlabGeneric});
        result_.files.push_back({"penta_generic_table.m",target.str()});
    }
