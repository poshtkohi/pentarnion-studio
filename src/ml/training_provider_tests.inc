const auto* trainingApi = penta_ml_query_training_v1(PENTA_ML_TRAINING_ABI_V1);

Tensor snapshot(const Tensor& input, bool trainable) {
    penta_ml_tensor_v1* result = nullptr;
    Error error{};
    check(trainingApi->snapshot(input.get(), trainable ? 1 : 0, PENTA_ML_MAX_TENSOR_BYTES,
                                &result, error.data(), error.size()), error);
    expect(result != nullptr, "A snapshot must return an owning handle");
    return Tensor(result);
}

std::vector<Tensor> differentiate(const Tensor& loss,
                                  std::initializer_list<const penta_ml_tensor_v1*> leaves) {
    std::vector<penta_ml_tensor_v1*> outputs(leaves.size());
    Error error{};
    check(trainingApi->grad(loss.get(), leaves.begin(), leaves.size(), PENTA_ML_MAX_TENSOR_BYTES,
                            outputs.data(), error.data(), error.size()), error);
    std::vector<Tensor> result;
    result.reserve(outputs.size());
    for (auto* output : outputs) result.emplace_back(output);
    return result;
}

std::array<Tensor, 3> update(const penta_ml_update_v1& params, const Tensor& weight, const Tensor& grad,
                              const Tensor* first = nullptr, const Tensor* second = nullptr) {
    std::array<penta_ml_tensor_v1*, 3> output{};
    Error error{};
    check(trainingApi->update(&params, weight.get(), grad.get(), first ? first->get() : nullptr,
                              second ? second->get() : nullptr, &output[0], &output[1], &output[2],
                              error.data(), error.size()), error);
    return {Tensor(output[0]), Tensor(output[1]), Tensor(output[2])};
}

Tensor take(const Tensor& input, std::initializer_list<uint64_t> selected) {
    penta_ml_tensor_v1* result = nullptr;
    Error error{};
    check(trainingApi->rows(input.get(), selected.begin(), selected.size(), PENTA_ML_MAX_TENSOR_BYTES,
                            &result, error.data(), error.size()), error);
    return Tensor(result);
}

double scalar(const Tensor& input) {
    expect(input && describe(input).rank == 0, "A rank-zero tensor was expected");
    return download<double>(input).at(0);
}

void close(double actual, double expected, double tolerance, std::string_view reason) {
    expect(std::abs(actual - expected) <= tolerance, reason);
}

void trainOn(penta_ml_device_v1 device) {
    expect(trainingApi && trainingApi->struct_size == sizeof(*trainingApi) &&
               trainingApi->abi_version == PENTA_ML_TRAINING_ABI_V1 &&
               (api->capabilities & PENTA_ML_CAP_TRAINING) &&
               penta_ml_query_training_v1(PENTA_ML_TRAINING_ABI_V1 + 1) == nullptr,
           "The independent training ABI is invalid");
    const auto three = upload<double>({}, PENTA_ML_F64, {3}, device);
    const auto zeroSource = upload<double>({}, PENTA_ML_F64, {0}, device);
    const auto unused = snapshot(three, true);
    const auto w = snapshot(three, true);
    const auto z = snapshot(three, true);
    auto sum = execute(request(PENTA_ML_ADD), w, &w);
    auto square = execute(request(PENTA_ML_MULTIPLY), sum, &sum);
    auto zero = execute(request(PENTA_ML_MULTIPLY), z, &zeroSource);
    const auto objective = execute(request(PENTA_ML_ADD), square, &zero);
    expect(describe(objective).device.kind == device.kind, "The training run moved off the requested device");
    close(scalar(objective), 36, 0, "A shared parameter produced the wrong loss");

    // Drop all intermediate tensor handles before backward. Their saved
    // graph storage must stay live until the retained objective is released.
    sum.reset();
    square.reset();
    zero.reset();
    const auto gradient = differentiate(objective, {w.get(), z.get(), unused.get()});
    close(scalar(gradient[0]), 24, 0, "Shared parameter gradient did not accumulate both paths");
    close(scalar(gradient[1]), 0, 0, "A mathematically zero gradient was omitted");
    expect(!gradient[2], "An unused parameter was replaced with a zero gradient");
    expect(!differentiate(gradient[0], {w.get()})[0], "A gradient unexpectedly retained its graph");

    const auto fresh = snapshot(three, true);
    const auto again = execute(request(PENTA_ML_ADD), fresh, &fresh);
    const auto repeatedLoss = execute(request(PENTA_ML_MULTIPLY), again, &again);
    const auto repeatedGradient = differentiate(repeatedLoss, {fresh.get()});
    close(scalar(repeatedGradient[0]), 24, 0, "Fresh differentiation retained an earlier gradient");

    penta_ml_update_v1 parameters{};
    parameters.struct_size = sizeof(parameters);
    parameters.optimizer = PENTA_ML_SGD;
    parameters.step = 1;
    parameters.max_bytes = PENTA_ML_MAX_TENSOR_BYTES;
    parameters.learning_rate = 0.1;
    const auto moved = update(parameters, three, gradient[0]);
    close(scalar(moved[0]), 0.6, 1e-14, "The single SGD update was incorrect");
    close(scalar(three), 3, 0, "A functional optimiser mutated its starting tensor");
    expect(!moved[1] && !moved[2], "Plain SGD allocated unwanted optimiser state");

    parameters.optimizer = PENTA_ML_ADAM;
    parameters.beta1 = 0.9;
    parameters.beta2 = 0.999;
    parameters.epsilon = 1e-8;
    const auto adam = update(parameters, three, gradient[0]);
    const auto oneAdamStep = 0.1 * 24.0 / (24.0 + 1e-8);
    close(scalar(adam[0]), 3 - oneAdamStep, 1e-13, "Adam bias correction was incorrect");
    close(scalar(adam[1]), 2.4, 1e-13, "Adam first moment was incorrect");
    close(scalar(adam[2]), 0.576, 1e-13, "Adam second moment was incorrect");
    parameters.step = 2;
    const auto continued = update(parameters, adam[0], gradient[0], &adam[1], &adam[2]);
    close(scalar(continued[0]), 3 - 2 * oneAdamStep, 1e-13, "Adam continuation was incorrect");

    std::array<penta_ml_tensor_v1*, 3> denied{three.get(), three.get(), three.get()};
    Error error{};
    parameters.optimizer = PENTA_ML_SGD;
    parameters.step = 1;
    parameters.learning_rate = std::numeric_limits<double>::max();
    expect(trainingApi->update(&parameters, three.get(), gradient[0].get(), nullptr, nullptr,
               &denied[0], &denied[1], &denied[2], error.data(), error.size()) != PENTA_ML_OK &&
               !denied[0] && !denied[1] && !denied[2],
           "A failed optimiser published a partial update");
    close(scalar(three), 3, 0, "A failed optimiser changed the original tensor");

    const auto data = upload<double>({3, 2}, PENTA_ML_F64, {1, 2, 3, 4, 5, 6}, device);
    const auto batch = take(data, {2, 0, 2});
    expect(download<double>(batch) == std::vector<double>{5, 6, 1, 2, 5, 6},
           "Reordered row gathering changed sample order");
    const auto trackedData = snapshot(data, true);
    const auto gathered = take(trackedData, {2, 0, 2});
    const auto total = execute(request(PENTA_ML_SUM), gathered);
    const auto rowGradient = differentiate(total, {trackedData.get()});
    expect(download<double>(rowGradient[0]) == std::vector<double>{1, 1, 0, 0, 2, 2},
           "Row selection failed to retain indices for backward");

    const auto prediction = upload<double>({2, 1}, PENTA_ML_F64, {0.1, 0.2}, device);
    const auto flat = upload<double>({2}, PENTA_ML_F64, {0.1, 0.2}, device);
    expectFailure(request(PENTA_ML_MSE), prediction, flat, PENTA_ML_ERROR_ARGUMENT);
    const auto logits = upload<double>({2}, PENTA_ML_F64, {1000, -1000}, device);
    const auto labels = upload<double>({2}, PENTA_ML_F64, {1, 0}, device);
    const auto bce = execute(request(PENTA_ML_BCE_LOGITS), logits, &labels);
    close(scalar(bce), 0, 1e-12, "Binary logit loss was unstable for extreme correct logits");
    close(scalar(execute(request(PENTA_ML_BINARY_ACCURACY), logits, &labels)), 1, 0,
          "Binary classification accuracy was incorrect");
    close(scalar(execute(request(PENTA_ML_MAE), three, &zeroSource)), 3, 0,
          "Mean absolute error was incorrect");

    const auto feature = upload<double>({2, 1}, PENTA_ML_F64, {0.7, -1}, device);
    const auto target = upload<double>({2, 1}, PENTA_ML_F64, {0.2, 0.0}, device);
    const auto bias = upload<double>({}, PENTA_ML_F64, {0.3}, device);
    const auto nonlinear = [&](double value, bool tracking) {
        auto weight = snapshot(upload<double>({1, 1}, PENTA_ML_F64, {value}, device), tracking);
        const auto product = execute(request(PENTA_ML_MATMUL), feature, &weight);
        const auto affine = execute(request(PENTA_ML_ADD), product, &bias);
        const auto rectified = execute(request(PENTA_ML_RELU), affine);
        const auto activated = execute(request(PENTA_ML_TANH), rectified);
        auto errorValue = execute(request(PENTA_ML_MSE), activated, &target);
        return std::pair{std::move(weight), std::move(errorValue)};
    };
    const auto [weight, loss] = nonlinear(1.3, true);
    const auto nonlinearGradient = differentiate(loss, {weight.get()});
    const auto small = 1e-5;
    const auto finiteDifference = (scalar(nonlinear(1.3 + small, false).second) -
                                   scalar(nonlinear(1.3 - small, false).second)) / (2 * small);
    close(download<double>(nonlinearGradient[0]).at(0), finiteDifference, 1e-9,
          "Nonlinear autograd disagreed with central finite differences");
}
