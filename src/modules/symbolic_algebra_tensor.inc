enum class TensorOperation { Product, Commutator, Associator };

std::optional<TensorOperation> algebraTensorOperation(std::string_view name) {
    if (name == "product_tensor") return TensorOperation::Product;
    if (name == "commutator_tensor") return TensorOperation::Commutator;
    if (name == "associator_tensor") return TensorOperation::Associator;
    return std::nullopt;
}

Vector tensorColumn(ScalarContext& context, const Table& table, TensorOperation operation,
                    std::size_t a, std::size_t b, std::size_t c) {
    Vector output(table.dimension(), context.integer(0));
    if (operation == TensorOperation::Associator) {
        std::vector<Row> coefficients(table.dimension());
        addAssociator(context, table, coefficients, 0, a, b, c);
        for (std::size_t row = 0; row < output.size(); ++row)
            if (const auto entry = coefficients[row].find(0); entry != coefficients[row].end())
                output[row] = entry->second;
    } else {
        for (const auto& term : table.product(a, b)) output[term.output] = term.value;
        if (operation == TensorOperation::Commutator)
            for (const auto& term : table.product(b, a))
                output[term.output] = context.sub(output[term.output], term.value);
    }
    return output;
}

Vector evaluateTensor(ScalarContext& context, const Table& table, TensorOperation operation,
                      const Vector& a, const Vector& b, const Vector& c) {
    auto product = table.multiply(a, b);
    if (operation == TensorOperation::Product) return product;
    const bool ternary = operation == TensorOperation::Associator;
    auto other = ternary ? table.multiply(a, table.multiply(b, c)) : table.multiply(b, a);
    if (ternary) product = table.multiply(product, c);
    for (std::size_t row = 0; row < product.size(); ++row)
        product[row] = context.sub(product[row], other[row]);
    return product;
}

class SwappedPair {
public:
    void check(ScalarContext& context, const Vector& original, const Vector& swapped) {
        for (std::size_t row = 0; row < original.size(); ++row) {
            if (zero_ && !context.isZero(original[row])) zero_ = false;
            if (symmetric_ && !context.isZero(context.sub(original[row], swapped[row]))) symmetric_ = false;
            if (antisymmetric_ && !context.isZero(context.add(original[row], swapped[row]))) antisymmetric_ = false;
        }
    }

    std::string_view label() const {
        if (zero_) return "zero";
        if (symmetric_) return "symmetric";
        if (antisymmetric_) return "antisymmetric";
        return "neither";
    }

private:
    bool zero_ = true, symmetric_ = true, antisymmetric_ = true;
};

Json algebraTensor(ScalarContext& context, const Table& table, const Json& request, TensorOperation operation) {
    const auto n = table.dimension();
    if (n > 8) throw Error(7, "Exact algebra tensors support dimensions 1 through 8.");
    const bool ternary = operation == TensorOperation::Associator;
    const std::size_t cCount = ternary ? n : 1;
    const std::size_t width = n * n * cCount;
    const auto flat = [=](std::size_t a, std::size_t b, std::size_t c) { return (a*n+b)*cCount+c; };
    std::vector<Vector> basis;
    basis.reserve(n);
    for (std::size_t i = 0; i < n; ++i) basis.push_back(basisVector(context, n, i));

    std::vector<Vector> columns(width);
    for (std::size_t a = 0; a < n; ++a)
        for (std::size_t b = 0; b < n; ++b)
            for (std::size_t c = 0; c < cCount; ++c) {
                context.tick();
                auto values = tensorColumn(context, table, operation, a, b, c);
                verifyEquation(context, values, evaluateTensor(context, table, operation, basis[a], basis[b], basis[c]));
                columns[flat(a,b,c)] = std::move(values);
            }

    SwappedPair firstPair, lastPair;
    for (std::size_t a = 0; a < n; ++a)
        for (std::size_t b = 0; b < n; ++b)
            for (std::size_t c = 0; c < cCount; ++c) {
                const auto& values = columns[flat(a,b,c)];
                firstPair.check(context, values, columns[flat(b,a,c)]);
                if (ternary) lastPair.check(context, values, columns[flat(a,c,b)]);
            }

    auto entries = Json::array();
    const auto coordinates = request.find("tensor_arguments");
    const bool contracted = coordinates != request.end();
    if (contracted) {
        const auto arity = ternary ? std::size_t{3} : std::size_t{2};
        if (!coordinates->is_array() || coordinates->size() != arity)
            throw Error(1, "Tensor contraction requires one exact vector for every input slot.");
        std::vector<Vector> arguments(arity);
        for (std::size_t slot = 0; slot < arity; ++slot) {
            const auto& supplied = coordinates->at(slot);
            if (!supplied.is_array() || supplied.size() != n)
                throw Error(1, "Each tensor argument must have one coordinate per basis vector.");
            for (const auto& raw : supplied) {
                if (!raw.is_string()) throw Error(1, "Tensor arguments require exact scalar expressions.");
                arguments[slot].push_back(context.parse(raw.get_ref<const std::string&>()));
            }
        }
        if (context.approximate() || context.complex())
            throw Error(1, "Tensor contraction uses exact real symbolic coordinates.");
        const auto& left = arguments.front();
        const auto& middle = ternary ? arguments[1] : arguments.back();
        const auto& right = arguments.back();
        Vector contraction(n, context.integer(0));
        for (std::size_t a = 0; a < n; ++a)
            for (std::size_t b = 0; b < n; ++b) {
                const auto pair = context.mul(left[a], middle[b]);
                if (context.isZero(pair)) continue;
                for (std::size_t c = 0; c < cCount; ++c) {
                    const auto weight = ternary ? context.mul(pair, right[c]) : pair;
                    if (context.isZero(weight)) continue;
                    const auto& values = columns[flat(a,b,c)];
                    for (std::size_t row = 0; row < n; ++row)
                        if (!context.isZero(values[row]))
                            contraction[row] = context.add(contraction[row], context.mul(weight, values[row]));
                }
            }
        const auto expected = evaluateTensor(context, table, operation, left, middle, right);
        for (std::size_t row = 0; row < n; ++row) {
            if (!context.isZero(context.expand(context.sub(contraction[row], expected[row]))))
                throw Error(4, "The tensor contraction failed symbolic verification.");
            entries.push_back(context.source(contraction[row]));
        }
    } else {
        for (std::size_t row = 0; row < n; ++row)
            for (const auto& column : columns) entries.push_back(context.source(column[row]));
    }
    return {{"entries", std::move(entries)}, {"rows", n}, {"columns", contracted ? 1 : width},
            {"dimension", n}, {"tensor_rank", ternary ? 4 : 3}, {"contracted", contracted},
            {"first_pair", firstPair.label()}, {"last_pair", ternary ? lastPair.label() : firstPair.label()},
            {"algebra_id", request.at("algebra_id")}, {"coefficient_domain", "Q"},
            {"flattening", ternary ? "output | first, second, third (third fastest)" :
                                     "output | first, second (second fastest)"},
            {"conditions", request.value("conditions", Json::array())},
            {"execution", "completed"}, {"verification", "exact_identity_checked"},
            {"evidence", "exact_identity_checked"}, {"coverage", "complete_for_declared_scope"},
            {"representation", contracted ? "exact_tensor_contraction" : "exact_algebra_tensor"}};
}
