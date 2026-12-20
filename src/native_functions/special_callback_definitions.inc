using SpecialAlgebraMap = std::map<std::string,algebra::universal::DefinitionPtr>;

SpecialAlgebraMap specialAlgebraDefinitions(const language::FunctionDefinition& root) {
    SpecialAlgebraMap definitions;
    std::set<const language::FunctionDefinition*> visited;
    auto schema = [&](const std::shared_ptr<const language::ValueSchema>& value) {
        if (value && value->algebra) definitions.emplace(value->algebra->hash(),value->algebra);
    };
    std::function<void(const language::FunctionDefinition&)> function;
    std::function<void(const language::ExprPtr&)> expression;
    std::function<void(const std::vector<language::Statement>&)> body;
    expression = [&](const auto& expr) {
        if (!expr) return;
        schema(expr->schema);
        for (const auto& child : expr->children) expression(child);
        if (expr->function && expr->function->native) function(*expr->function);
    };
    body = [&](const auto& statements) {
        for (const auto& statement : statements) {
            schema(statement.declaredSchema);
            expression(statement.expression);
            for (const auto& argument : statement.arguments) expression(argument);
            body(statement.body);
            body(statement.alternative);
        }
    };
    function = [&](const auto& definition) {
        if (!visited.insert(&definition).second) return;
        schema(definition.resultSchema);
        for (const auto& parameter : definition.parameters) schema(parameter.schema);
        for (const auto& parameterSchema : definition.parameterSchemas) schema(parameterSchema);
        body(definition.body);
    };
    function(root);
    return definitions;
}

// Directional derivative of a real-intrinsic holomorphic function on a
// Euclidean quadratic slice q=a+v, v*v=-||v||^2. This differentiates every
// real coordinate, including changes of the imaginary direction.
void quadraticSpecialDerivative(std::string_view name, std::span<const double> parameters,
        const double* argument, const double* direction, std::size_t width, double* output) {
    double radius=0;
    for (std::size_t i=1;i<width;++i) radius=std::hypot(radius,argument[i]);
    if (radius==0) {
        const auto derivative=algebra::special_math::derivative(name,{argument[0],0},parameters);
        if (derivative.imag()!=0) throw std::domain_error("Real quadratic slice derivative does not remain real.");
        for (std::size_t i=0;i<width;++i) output[i]=derivative.real()*direction[i];
        return;
    }
    double radiusDirection=0;
    for (std::size_t i=1;i<width;++i) radiusDirection+=(argument[i]/radius)*direction[i];
    const std::complex<double> z{argument[0],radius};
    const auto value=algebra::special_math::evaluate(name,z,parameters);
    const auto differential=algebra::special_math::derivative(name,z,parameters)*
        std::complex<double>{direction[0],radiusDirection};
    output[0]=differential.real();
    for (std::size_t i=1;i<width;++i) {
        const auto unit=argument[i]/radius;
        output[i]=differential.imag()*unit+
            (value.imag()/radius)*(direction[i]-unit*radiusDirection);
    }
}
