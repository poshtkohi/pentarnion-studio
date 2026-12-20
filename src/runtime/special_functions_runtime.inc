    std::optional<Value> specialFunctionCall(const Expr& expression,const std::vector<Value>& arguments) {
        const auto& name = expression.text;
        const auto count = algebra::special_math::parameterCount(name);
        if (!count) return {};
        const auto span = expression.span;
        if (arguments.size() != *count + 1)
            fail("R1004", name + " requires the real parameters followed by its argument.", span);
        const std::size_t argumentIndex = algebra::special_math::argumentFirst(name) ? 0 : *count;
        const auto& operand = arguments[argumentIndex];
        if (algebra::special_math::argumentFirst(name) &&
            (std::holds_alternative<I>(operand) || std::holds_alternative<double>(operand))) return {};
        const bool legacyErrorFunction = name == "erf" || name == "erfc";
        if (legacyErrorFunction) {
            if (std::holds_alternative<I>(operand) || std::holds_alternative<double>(operand) ||
                std::holds_alternative<std::complex<double>>(operand)) return {};
            if (const auto* matrix = std::get_if<MatrixValue>(&operand); matrix && !(*matrix)->pentarnion) return {};
            if (const auto* item = std::get_if<UniversalElement>(&operand)) {
                const auto& kind = item->definition()->builtinKind();
                if (kind == "real" || kind == "complex") return {};
            }
            if (const auto* matrix = std::get_if<UniversalMatrix>(&operand)) {
                const auto& kind = (*matrix)->algebra->builtinKind();
                if (kind == "real" || kind == "complex") return {};
            }
        }
        std::vector<double> parameters;
        parameters.reserve(*count);
        for (std::size_t i = 0; i < arguments.size(); ++i)
            if (i != argumentIndex) parameters.push_back(finite(real(arguments[i], span), span));

        auto evaluate = [&](const Value& argument) -> Value {
            tick(span);
            if (const auto* value = std::get_if<P>(&argument))
                return algebra::specialFunction(name, *value, parameters);
            if (const auto* value = std::get_if<std::complex<double>>(&argument))
                return algebra::special_math::evaluate(name, *value, parameters);
            if (const auto* value = std::get_if<UniversalElement>(&argument)) {
                const auto dimension=value->definition()->dimension();
                universalCharge(value->definition(), span, dimension*dimension*dimension);
                return algebra::universal::specialFunction(name, *value, parameters);
            }
            return finite(algebra::special_math::evaluateReal(name, real(argument, span), parameters), span);
        };
        try {
            if (const auto* matrix = std::get_if<MatrixValue>(&operand)) {
                const auto& input = **matrix;
                auto result = newMatrix(input.rows, input.columns, input.pentarnion, span);
                result->fixedShape = input.fixedShape;
                for (const auto& entry : input.values) {
                    const Value evaluated = evaluate(input.pentarnion ? Value(entry) : Value(entry.coefficients()[0]));
                    result->values.push_back(element(evaluated, span));
                }
                return Value(MatrixValue(std::move(result)));
            }
            if (const auto* matrix = std::get_if<UniversalMatrix>(&operand)) {
                const auto& input = **matrix;
                auto result = newUniversalMatrix(input.algebra, input.rows, input.columns, span);
                result->fixedShape = input.fixedShape;
                const auto width = input.algebra->dimension();
                for (std::size_t n = 0; n < input.rows * input.columns; ++n) {
                    const auto entry = universalMatrixElement(input, n / input.columns, n % input.columns, span);
                    const auto evaluated = std::get<UniversalElement>(evaluate(Value(entry)));
                    std::copy(evaluated.coefficients().begin(), evaluated.coefficients().end(),
                        result->values.begin() + n * width);
                }
                return Value(UniversalMatrix(std::move(result)));
            }
            return evaluate(operand);
        } catch (const Failure&) { throw; } catch (const algebra::universal::Error& error) {
            fail(error.code, error.what(), span);
        } catch (const std::domain_error& error) {
            fail("R1001", error.what(), span);
        } catch (const std::overflow_error& error) {
            fail("R1001", error.what(), span);
        } catch (const std::runtime_error& error) {
            fail("R1001", error.what(), span);
        }
    }
