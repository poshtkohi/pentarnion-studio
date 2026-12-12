namespace algebra {

int32_t product(const penta_ml_tensor_v1* left, const penta_ml_tensor_v1* right,
                const penta_ml_tensor_v1* table, uint64_t maxBytes, penta_ml_tensor_v1** result,
                char* error, uint64_t capacity) noexcept {
    if (result) *result = nullptr;
    return guarded([&] {
        if (!left || !right || !table || !result) {
            fail(PENTA_ML_ERROR_ARGUMENT, "An ML algebra product requires two operands, a table and a result.");
        }
        const auto& a = left->description;
        const auto& b = right->description;
        const auto& c = table->description;
        if (!sameDevice(a.device, b.device) || !sameDevice(a.device, c.device)) {
            fail(PENTA_ML_ERROR_DEVICE, "ML algebra operands and their table must use the same device.");
        }
        if (a.dtype != b.dtype || a.dtype != c.dtype || !isFloat(a.dtype)) {
            fail(PENTA_ML_ERROR_ARGUMENT, "ML algebra operands and their table must share a floating dtype.");
        }
        if (table->value.requires_grad()) {
            fail(PENTA_ML_ERROR_ARGUMENT, "ML algebra products require an unrecorded structure-constant table.");
        }
        auto aBatch = readShape(a.rank, a.shape);
        auto bBatch = readShape(b.rank, b.shape);
        if (aBatch.empty() || bBatch.empty() || aBatch.back() <= 0 || aBatch.back() != bBatch.back()) {
            fail(PENTA_ML_ERROR_ARGUMENT, "ML algebra operands must have the same positive last-axis dimension.");
        }
        const auto dimension = aBatch.back();
        if (readShape(c.rank, c.shape) != Shape{dimension, dimension, dimension}) {
            fail(PENTA_ML_ERROR_ARGUMENT, "An ML algebra table must have shape [dimension,dimension,dimension].");
        }
        aBatch.pop_back();
        bBatch.pop_back();
        auto outShape = broadcast(aBatch, bBatch);
        outShape.push_back(dimension);
        const auto limit = std::min(maxBytes, PENTA_ML_MAX_TENSOR_BYTES);
        const auto resultBytes = checkedByteCount(outShape, a.dtype, limit);
        // The table was checked as a nonempty tensor at import, which bounds
        // dimension cubed and thus also the squared inner contraction extent.
        const auto inner = dimension * dimension;
        auto outerShape = outShape;
        outerShape.back() = inner;
        const auto outerBytes = checkedByteCount(outerShape, a.dtype, limit);
        const bool recording = left->value.requires_grad() || right->value.requires_grad();
        // A broadcast multiply can produce a layout which requires a
        // contiguous copy before the matrix product. Reverse mode can also
        // materialize derivatives of that pairwise product and both operands.
        const auto workBytes = recording ? 4 * outerBytes + 3 * resultBytes : 2 * outerBytes;
        if (workBytes > limit - resultBytes) {
            fail(PENTA_ML_ERROR_LIMIT, "The ML algebra contraction exceeds the checked working-set allowance.");
        }
        const auto batch = static_cast<int64_t>(resultBytes / dtypeSize(a.dtype)) / dimension;
        configureExecution();
        at::AutoGradMode gradMode(recording);
        Reservation scratch(recording ? 0 : workBytes);
        makeHandle(result, descriptor(outShape, a.dtype, a.device, resultBytes), [&] {
            // Fixed contraction order keeps the largest intermediate at
            // [batch,n,n], while the ATen multiply and matrix product record
            // both operand paths, including all broadcast contributions.
            const auto pairwise = at::mul(left->value.unsqueeze(-1), right->value.unsqueeze(-2));
            return at::mm(pairwise.reshape({batch, inner}), table->value.reshape({inner, dimension}))
                .reshape(outShape).contiguous();
        }, recording ? left : nullptr, recording ? right : nullptr, recording ? workBytes : 0,
           recording ? table : nullptr);
    }, error, capacity);
}

} // namespace algebra

const penta_ml_algebra_api_v1 algebraProvider{
    sizeof(penta_ml_algebra_api_v1), PENTA_ML_ALGEBRA_ABI_V1, algebra::product
};
