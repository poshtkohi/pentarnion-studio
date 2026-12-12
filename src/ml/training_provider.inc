namespace training {

using Owned = std::unique_ptr<penta_ml_tensor_v1>;

// Each Studio call is admitted against the host thread budget. Keep autograd
// Engine evaluation on this caller lane as well as the ATen thread pool.
class SingleLaneBackward {
public:
    SingleLaneBackward() : state_(c10::AutogradState::get_tls_state()),
                           previous_(state_.get_multithreading_enabled()) {
        state_.set_multithreading_enabled(false);
    }
    ~SingleLaneBackward() { state_.set_multithreading_enabled(previous_); }

private:
    c10::AutogradState& state_;
    bool previous_;
};

bool matches(const penta_ml_tensor_desc_v1& expected, const penta_ml_tensor_desc_v1& actual) {
    return expected.dtype == actual.dtype && sameDevice(expected.device, actual.device) &&
        expected.rank == actual.rank && expected.byte_count == actual.byte_count &&
        std::equal(expected.shape, expected.shape + expected.rank, actual.shape);
}

uint64_t tensorBytes(const penta_ml_tensor_desc_v1& desc, uint64_t maximum) {
    return checkedByteCount(readShape(desc.rank, desc.shape), desc.dtype, maximum);
}

void requireFinite(const at::Tensor& value, const char* message) {
    if (!at::isfinite(value).all().item<bool>())
        fail(PENTA_ML_ERROR_ARGUMENT, message);
}

Owned own(at::Tensor value, const penta_ml_tensor_desc_v1& desc) {
    penta_ml_tensor_v1* result = nullptr;
    makeHandle(&result, desc, [&] { return std::move(value); });
    return Owned(result);
}

int32_t finite(const penta_ml_tensor_v1* input, char* error, uint64_t capacity) noexcept {
    return guarded([&] {
        if (!input) fail(PENTA_ML_ERROR_ARGUMENT, "Tensor finiteness requires a live ML tensor handle.");
        if (isFloat(input->description.dtype)) {
            configureExecution();
            at::NoGradGuard noGrad;
            requireFinite(input->value, "This tensor contains a nonfinite value.");
        }
    }, error, capacity);
}

int32_t snapshot(const penta_ml_tensor_v1* input, uint32_t requiresGrad, uint64_t maxBytes,
                 penta_ml_tensor_v1** result, char* error, uint64_t capacity) noexcept {
    if (result) *result = nullptr;
    return guarded([&] {
        if (!input || !result || requiresGrad > 1)
            fail(PENTA_ML_ERROR_ARGUMENT, "A live input, gradient flag and snapshot output are required.");
        if (requiresGrad && !isFloat(input->description.dtype))
            fail(PENTA_ML_ERROR_ARGUMENT, "A trainable ML tensor must have dtype float32 or float64.");
        (void)tensorBytes(input->description, maxBytes);
        configureExecution();
        at::NoGradGuard noGrad;
        makeHandle(result, input->description, [&] {
            auto copy = input->value.detach().clone();
            if (requiresGrad) {
                requireFinite(copy, "A trainable ML tensor must have finite initial values.");
                copy.set_requires_grad(true);
            }
            return copy;
        });
    }, error, capacity);
}

int32_t grad(const penta_ml_tensor_v1* loss, const penta_ml_tensor_v1* const* leaves,
             uint64_t count, uint64_t maxBytes, penta_ml_tensor_v1** gradients,
             char* error, uint64_t capacity) noexcept {
    if (gradients && count <= PENTA_ML_MAX_GRADIENTS)
        std::fill_n(gradients, count, nullptr);
    return guarded([&] {
        if (!loss || !leaves || !gradients || !count || count > PENTA_ML_MAX_GRADIENTS)
            fail(PENTA_ML_ERROR_ARGUMENT, "Gradient evaluation requires a loss and one to 1024 trainable leaves.");
        if (loss->description.rank != 0 || !isFloat(loss->description.dtype))
            fail(PENTA_ML_ERROR_ARGUMENT, "The ML objective must return a floating rank-zero tensor.");
        (void)tensorBytes(loss->description, maxBytes);

        std::vector<at::Tensor> inputs;
        inputs.reserve(static_cast<std::size_t>(count));
        std::unordered_set<const penta_ml_tensor_v1*> checked;
        uint64_t outputBytes = 0;
        for (uint64_t index = 0; index < count; ++index) {
            const auto* leaf = leaves[index];
            if (!leaf || !leaf->value.is_leaf() || !leaf->value.requires_grad() || !checked.insert(leaf).second)
                fail(PENTA_ML_ERROR_ARGUMENT, "Pass each distinct trainable parameter leaf exactly once to grad.");
            outputBytes += tensorBytes(leaf->description, maxBytes);
            if (outputBytes > totalLimit)
                fail(PENTA_ML_ERROR_LIMIT, "ML gradients exceed the checked provider memory allowance.");
            inputs.push_back(leaf->value);
        }

        configureExecution();
        at::NoGradGuard noGrad;
        SingleLaneBackward oneLane;
        requireFinite(loss->value, "The ML objective returned a nonfinite scalar.");
        // A constant objective has no graph. All requested leaves are unused.
        if (!loss->value.requires_grad())
            return;

        // Keep caller outputs null until every gradient is checked and staged.
        Reservation backwardWork(outputBytes);
        const auto computed = torch::autograd::grad({loss->value}, inputs, {}, false, false, true);
        std::vector<Owned> staged(static_cast<std::size_t>(count));
        for (uint64_t index = 0; index < count; ++index) {
            if (!computed[index].defined())
                continue;
            auto value = computed[index].detach().contiguous();
            requireFinite(value, "The backward pass produced a nonfinite gradient.");
            staged[index] = own(std::move(value), leaves[index]->description);
        }
        for (uint64_t index = 0; index < count; ++index)
            gradients[index] = staged[index].release();
    }, error, capacity);
}

int32_t rows(const penta_ml_tensor_v1* input, const uint64_t* indices, uint64_t count,
             uint64_t maxBytes, penta_ml_tensor_v1** result, char* error, uint64_t capacity) noexcept {
    if (result) *result = nullptr;
    return guarded([&] {
        if (!input || !result || input->description.rank == 0 || !indices || count == 0)
            fail(PENTA_ML_ERROR_ARGUMENT, "ML row selection requires a tensor with a sample axis and one or more rows.");
        const auto& desc = input->description;
        auto shape = readShape(desc.rank, desc.shape);
        const auto available = static_cast<uint64_t>(shape.front());
        if (count > std::min(maxBytes, PENTA_ML_MAX_TENSOR_BYTES) / sizeof(int64_t))
            fail(PENTA_ML_ERROR_LIMIT, "The ML sample index buffer exceeds the checked allowance.");
        shape.front() = static_cast<int64_t>(count);
        const auto outputBytes = checkedByteCount(shape, desc.dtype, maxBytes);
        const auto indexBytes = count * sizeof(int64_t);
        Reservation scratch(indexBytes * (desc.device.kind == PENTA_ML_CUDA ? 2 : 1));
        std::vector<int64_t> index;
        index.reserve(static_cast<std::size_t>(count));
        for (uint64_t row = 0; row < count; ++row) {
            if (indices[row] >= available)
                fail(PENTA_ML_ERROR_ARGUMENT, "An ML batch row is outside the input sample axis.");
            index.push_back(static_cast<int64_t>(indices[row]));
        }

        configureExecution();
        const auto recording = input->value.requires_grad();
        at::AutoGradMode gradMode(recording);
        makeHandle(result, descriptor(shape, desc.dtype, desc.device, outputBytes), [&] {
            auto host = at::from_blob(index.data(), {static_cast<int64_t>(count)},
                                      at::TensorOptions().dtype(at::kLong).device(at::kCPU));
            // index_select saves indices when recording, so it needs owned
            // storage even on CPU after the import buffer leaves scope.
            auto device = host.to(torchDevice(desc.device), at::kLong, false, true);
            return at::index_select(input->value, 0, device).contiguous();
        }, recording ? input : nullptr, nullptr, recording ? indexBytes : 0);
    }, error, capacity);
}

bool validUnitInterval(double value) noexcept {
    return std::isfinite(value) && value >= 0 && value < 1;
}

double biasCorrection(double beta, uint64_t step) {
    // Avoid cancellation for beta close to one and accept a zero decay.
    return beta == 0 ? 1.0 : -std::expm1(static_cast<double>(step) * std::log(beta));
}

int32_t update(const penta_ml_update_v1* request, const penta_ml_tensor_v1* weights,
               const penta_ml_tensor_v1* gradient, const penta_ml_tensor_v1* first,
               const penta_ml_tensor_v1* second, penta_ml_tensor_v1** nextWeights,
               penta_ml_tensor_v1** nextFirst, penta_ml_tensor_v1** nextSecond,
               char* error, uint64_t capacity) noexcept {
    if (nextWeights) *nextWeights = nullptr;
    if (nextFirst) *nextFirst = nullptr;
    if (nextSecond) *nextSecond = nullptr;
    return guarded([&] {
        if (!request || request->struct_size < sizeof(*request) || !weights || !gradient ||
            !nextWeights || !nextFirst || !nextSecond || nextWeights == nextFirst ||
            nextWeights == nextSecond || nextFirst == nextSecond)
            fail(PENTA_ML_ERROR_ARGUMENT, "An ML optimiser step requires a sized request and distinct output slots.");
        const auto& d = weights->description;
        if (!isFloat(d.dtype) || !matches(d, gradient->description) ||
            (first && !matches(d, first->description)) || (second && !matches(d, second->description)))
            fail(PENTA_ML_ERROR_ARGUMENT, "Weights, gradients and moments must use one floating shape, dtype and device.");
        if (!request->step || !std::isfinite(request->learning_rate) || request->learning_rate <= 0)
            fail(PENTA_ML_ERROR_ARGUMENT, "An ML optimiser requires a positive learning rate and one-based parameter step.");

        const auto bytes = tensorBytes(d, request->max_bytes);
        const bool adam = request->optimizer == PENTA_ML_ADAM;
        if (!adam && request->optimizer != PENTA_ML_SGD)
            fail(PENTA_ML_ERROR_UNSUPPORTED, "Choose SGD or Adam for this ML update.");
        const bool momentum = !adam && request->momentum > 0;
        if (adam) {
            if (!validUnitInterval(request->beta1) || !validUnitInterval(request->beta2) ||
                !std::isfinite(request->epsilon) || request->epsilon <= 0)
                fail(PENTA_ML_ERROR_ARGUMENT, "Adam beta values must be in [0,1) and epsilon must be positive.");
        } else if (!validUnitInterval(request->momentum)) {
            fail(PENTA_ML_ERROR_ARGUMENT, "SGD momentum must be in [0,1).");
        }
        const bool needsFirst = (adam || momentum) && request->step > 1;
        const bool needsSecond = adam && request->step > 1;
        if (needsFirst != static_cast<bool>(first) || needsSecond != static_cast<bool>(second))
            fail(PENTA_ML_ERROR_ARGUMENT, "Optimiser moments do not match the parameter's current step.");

        configureExecution();
        at::NoGradGuard noGrad;
        requireFinite(weights->value, "The existing weights are nonfinite.");
        requireFinite(gradient->value, "The step received a nonfinite gradient.");
        if (first) requireFinite(first->value, "The first optimiser moment is nonfinite.");
        if (second && !at::ge(second->value, 0).all().item<bool>())
            fail(PENTA_ML_ERROR_ARGUMENT, "The existing Adam second moment is negative or nonfinite.");
        if (second) requireFinite(second->value, "The second optimiser moment is nonfinite.");

        Reservation work(bytes * (adam ? 6 : 2));
        at::Tensor direction = gradient->value;
        Owned stagedFirst, stagedSecond;
        if (adam) {
            auto firstMoment = first ? at::add(at::mul(first->value, request->beta1),
                                               gradient->value, 1 - request->beta1) :
                                       at::mul(gradient->value, 1 - request->beta1);
            auto squared = at::mul(gradient->value, gradient->value);
            auto secondMoment = second ? at::add(at::mul(second->value, request->beta2),
                                                  squared, 1 - request->beta2) :
                                          at::mul(squared, 1 - request->beta2);
            auto denominator = at::sqrt(at::div(secondMoment, biasCorrection(request->beta2, request->step)));
            denominator.add_(request->epsilon);
            direction = at::div(at::div(firstMoment, biasCorrection(request->beta1, request->step)), denominator);
            requireFinite(firstMoment, "Adam produced a nonfinite first moment.");
            requireFinite(secondMoment, "Adam produced a nonfinite second moment.");
            stagedFirst = own(std::move(firstMoment), d);
            stagedSecond = own(std::move(secondMoment), d);
        } else if (momentum) {
            direction = first ? at::add(gradient->value, first->value, request->momentum) :
                                gradient->value.clone();
            requireFinite(direction, "SGD produced a nonfinite momentum buffer.");
            stagedFirst = own(direction, d);
        }
        auto candidate = at::add(weights->value, direction, -request->learning_rate).contiguous();
        requireFinite(candidate, "The optimiser step would produce nonfinite weights.");
        auto stagedWeights = own(std::move(candidate), d);
        *nextWeights = stagedWeights.release();
        *nextFirst = stagedFirst.release();
        *nextSecond = stagedSecond.release();
    }, error, capacity);
}
} // namespace training

const penta_ml_training_api_v1 trainingProvider{
    sizeof(penta_ml_training_api_v1), PENTA_ML_TRAINING_ABI_V1,
    training::snapshot, training::grad, training::rows, training::update, training::finite
};