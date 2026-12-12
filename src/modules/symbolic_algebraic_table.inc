using AlgebraicMatrix = CertifiedMatrix<Number>;
using quadratic_field::checkReduction;
using quadratic_field::exactIdentity;
using quadratic_field::exactProduct;
using quadratic_field::exactReduce;

struct AlgebraicTerm {
    std::size_t left, right, output;
    Number coefficient;
};

AlgebraicMatrix algebraicMatrix(ScalarContext& context, Field& field, const Json& raw,
                                std::size_t rows, std::size_t columns) {
    if (!raw.is_array() || raw.size() != rows * columns)
        throw Error(1, "Exact algebraic entries do not match their declared matrix shape.");
    AlgebraicMatrix result(rows, columns);
    for (std::size_t i = 0; i < raw.size(); ++i) {
        const auto& item = raw.at(i);
        result.entries[i] = field.read(expressionGraph(context,
            item.is_string() ? context.parse(item.get_ref<const std::string&>())
                             : context.rational(rational(context, item).str())));
    }
    return result;
}

AlgebraicMatrix transposed(const AlgebraicMatrix& matrix) {
    AlgebraicMatrix result(matrix.columns, matrix.rows);
    for (std::size_t row = 0; row < matrix.rows; ++row)
        for (std::size_t column = 0; column < matrix.columns; ++column)
            result(column, row) = matrix(row, column);
    return result;
}

AlgebraicMatrix algebraicColumn(const AlgebraicMatrix& matrix, std::size_t column) {
    AlgebraicMatrix result(matrix.rows, 1);
    for (std::size_t row = 0; row < matrix.rows; ++row) result(row, 0) = matrix(row, column);
    return result;
}

AlgebraicMatrix multiplyTable(ScalarContext& context, Field& field,
                              const std::vector<AlgebraicTerm>& terms,
                              const AlgebraicMatrix& left, std::size_t leftColumn,
                              const AlgebraicMatrix& right, std::size_t rightColumn) {
    AlgebraicMatrix result(left.rows, 1);
    context.tick(terms.size());
    for (const auto& term : terms) {
        const auto& x = left(term.left, leftColumn);
        const auto& y = right(term.right, rightColumn);
        if (x == Number{} || y == Number{}) continue;
        auto& target = result(term.output, 0);
        target = field.add(target, field.multiply(term.coefficient, field.multiply(x, y)));
    }
    return result;
}

Json algebraicRepresentation(ScalarContext& context, const Field& field, const AlgebraicMatrix& matrix,
                             std::size_t& outputBytes) {
    Json entries = Json::array(), coordinates = Json::array();
    for (const auto& entry : matrix.entries) {
        auto source = field.source(entry);
        outputBytes += source.size();
        auto coordinate = Json::array();
        for (std::size_t i = 0; i < field.degree(); ++i) {
            context.tick();
            auto text = coefficient(entry.coefficients, i).str();
            outputBytes += text.size();
            if (outputBytes > 1024 * 1024)
                throw Error(7, "The algebraic table certificate exceeds its output allowance.");
            coordinate.push_back(std::move(text));
        }
        entries.push_back(std::move(source));
        coordinates.push_back(std::move(coordinate));
    }
    return {{"rows", matrix.rows}, {"columns", matrix.columns}, {"entries", std::move(entries)},
            {"power_basis_coefficients", std::move(coordinates)}};
}

std::vector<AlgebraicTerm> algebraicTerms(ScalarContext& context, Field& field,
                                         const Json& request, std::size_t n, bool fromDefinition) {
    std::vector<AlgebraicTerm> result;
    if (!fromDefinition) {
        const auto products = algebraicMatrix(context, field, request.at("entries"), n * n, n);
        for (std::size_t left = 0; left < n; ++left)
            for (std::size_t right = 0; right < n; ++right)
                for (std::size_t output = 0; output < n; ++output) {
                    const auto& value = products(left * n + right, output);
                    if (value != Number{}) result.push_back({left, right, output, value});
                }
        return result;
    }

    if (request.at("coefficient_domain") != "rational")
        throw Error(1, "An immutable source algebra must have exact rational coefficients.");
    const auto& terms = request.at("terms");
    if (!terms.is_array() || terms.size() > n * n * n)
        throw Error(1, "Invalid sparse exact source multiplication table.");
    std::vector<bool> seen(n * n * n);
    const auto index = [n](const Json& value) {
        if (!value.is_number_integer() || value.get<std::size_t>() >= n)
            throw Error(1, "An exact source multiplication index lies outside its dimension.");
        return value.get<std::size_t>();
    };
    for (const auto& term : terms) {
        context.tick();
        if (!term.is_array() || term.size() != 4)
            throw Error(1, "An exact source term needs three indices and a rational coefficient.");
        const auto left = index(term.at(0)), right = index(term.at(1)), output = index(term.at(2));
        const auto slot = (left * n + right) * n + output;
        if (seen[slot]) throw Error(1, "Duplicate coefficient in the exact source multiplication table.");
        seen[slot] = true;
        auto value = rational(context, term.at(3));
        if (value != 0) result.push_back({left, right, output, Number{Polynomial{std::move(value)}}});
    }
    return result;
}

Json algebraicTable(ScalarContext& context, Field& field, const Json& request, bool fromDefinition) {
    const auto n = request.at(fromDefinition ? "dimension" : "matrix_columns").get<std::size_t>();
    if (n < 1 || n > 8)
        throw Error(7, "Exact algebraic tables support dimensions 1 through 8.");
    if (!fromDefinition && request.at("matrix_rows").get<std::size_t>() != n * n)
        throw Error(1, "Supply an n^2 by n ordered multiplication table.");
    const auto identity = exactIdentity<Number>(n);
    const auto terms = algebraicTerms(context, field, request, n, fromDefinition);
    const auto optionalMatrix = [&](const char* name, std::size_t columns) -> std::optional<AlgebraicMatrix> {
        if (!request.contains(name)) return std::nullopt;
        return algebraicMatrix(context, field, request.at(name), n, columns);
    };
    const auto basis = optionalMatrix(fromDefinition ? "point" : "basis", n).value_or(identity);
    const auto unit = optionalMatrix("unit", 1);
    const auto conjugation = optionalMatrix("conjugation", n);
    const auto metric = optionalMatrix("metric", n);
    const auto left = optionalMatrix("left", 1);
    const auto right = optionalMatrix("right", 1);
    if (left.has_value() != right.has_value())
        throw Error(1, "Supply both ordered product operands.");
    if (context.approximate())
        throw Error(1, "A certified algebraic table requires exact input.");
    const auto conditions = field.verifiedConditions();
    const auto reduction = exactReduce(field, basis);
    checkReduction(field, basis, reduction);
    Json report = field.metadata();
    if (fromDefinition) report["algebra_id"] = request.at("algebra_id");
    report.update(Json{{"execution", "completed"}, {"representation", "algebraic_multiplication_table"},
                       {"coverage", "complete_for_declared_scope"}, {"evidence", "exact_identity_checked"},
                       {"conditions", Json::array()}, {"verified_input_conditions", conditions},
                       {"rank", reduction.pivots.size()}, {"products_verified", 0}});
    if (reduction.pivots.size() != n) {
        report.update(Json{{"outcome", "singular"}, {"verification", "exact_rank_verified"},
                           {"diagnostic", "The supplied exact algebraic basis matrix is singular."},
                           {"invertible", false}});
        return report;
    }
    const auto& inverse = reduction.transform;
    if (exactProduct(field, basis, inverse) != identity || exactProduct(field, inverse, basis) != identity)
        throw Error(4, "An algebraic basis inverse failed exact verification.");

    std::vector<AlgebraicTerm> transformedTerms;
    AlgebraicMatrix products(n * n, n);
    const auto transportProduct = [&](const AlgebraicMatrix& lhs, std::size_t i,
                                      const AlgebraicMatrix& rhs, std::size_t j) {
        const auto oldProduct = multiplyTable(context, field, terms, lhs, i, rhs, j);
        const auto transformed = exactProduct(field, inverse, oldProduct);
        if (exactProduct(field, basis, transformed) != oldProduct)
            throw Error(4, "An ordered algebraic product failed exact reconstruction.");
        return transformed;
    };
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) {
            const auto transformed = transportProduct(basis, i, basis, j);
            for (std::size_t k = 0; k < n; ++k) {
                const auto& coordinate = transformed(k, 0);
                products(i * n + j, k) = coordinate;
                if (coordinate != Number{}) transformedTerms.push_back({i, j, k, coordinate});
            }
        }

    std::size_t outputBytes = 0;
    report.update(algebraicRepresentation(context, field, products, outputBytes));
    auto matrices = Json::object();
    const auto store = [&](const char* name, const AlgebraicMatrix& value) {
        matrices[name] = algebraicRepresentation(context, field, value, outputBytes);
    };
    store("basis_matrix", basis);
    store("inverse_basis", inverse);
    if (unit) {
        const auto transported = exactProduct(field, inverse, *unit);
        if (exactProduct(field, basis, transported) != *unit)
            throw Error(4, "The algebraic unit failed exact reconstruction.");
        for (std::size_t i = 0; i < n; ++i) {
            const auto expected = algebraicColumn(identity, i);
            if (multiplyTable(context, field, terms, *unit, 0, identity, i) != expected
                || multiplyTable(context, field, terms, identity, i, *unit, 0) != expected)
                throw Error(1, "The supplied algebraic unit fails a two-sided identity.");
        }
        store("unit", transported);
    }
    if (conjugation) {
        if (exactProduct(field, *conjugation, *conjugation) != identity)
            throw Error(1, "The supplied algebraic conjugation is not an involution.");
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j) {
                const auto original = multiplyTable(context, field, terms, identity, i, identity, j);
                if (exactProduct(field, *conjugation, original)
                    != multiplyTable(context, field, terms, *conjugation, j, *conjugation, i))
                    throw Error(1, "The supplied algebraic conjugation does not reverse products.");
            }
        const auto image = exactProduct(field, *conjugation, basis);
        const auto transported = exactProduct(field, inverse, image);
        if (exactProduct(field, basis, transported) != image)
            throw Error(4, "The algebraic conjugation failed exact reconstruction.");
        store("conjugation", transported);
    }
    if (metric) {
        if (transposed(*metric) != *metric)
            throw Error(1, "The supplied algebraic bilinear metric must be symmetric.");
        const auto transported = exactProduct(field, transposed(basis), exactProduct(field, *metric, basis));
        if (exactProduct(field, transposed(inverse), exactProduct(field, transported, inverse)) != *metric)
            throw Error(4, "The algebraic bilinear metric failed exact reconstruction.");
        store("metric", transported);
    }
    if (left && right) {
        const auto ordered = multiplyTable(context, field, transformedTerms, *left, 0, *right, 0);
        if (ordered != transportProduct(exactProduct(field, basis, *left), 0,
                                         exactProduct(field, basis, *right), 0))
            throw Error(4, "The ordered algebraic coordinate product failed exact reconstruction.");
        store("product", ordered);
    }
    report["matrices"] = std::move(matrices);
    report["outcome"] = "transformed";
    report["verification"] = "exact_residual_verified";
    report["invertible"] = true;
    report["products_verified"] = n * n;
    return report;
}
