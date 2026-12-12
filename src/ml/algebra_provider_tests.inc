const auto* algebraApi = penta_ml_query_algebra_v1(PENTA_ML_ALGEBRA_ABI_V1);

Tensor algebraProduct(const Tensor& left, const Tensor& right, const Tensor& table) {
    penta_ml_tensor_v1* output = nullptr;
    Error error{};
    check(algebraApi->product(left.get(), right.get(), table.get(), PENTA_ML_MAX_TENSOR_BYTES,
                             &output, error.data(), error.size()), error);
    expect(output != nullptr, "The algebra product did not return an owning handle");
    return Tensor(output);
}

void expectAlgebraFailure(const Tensor& left, const Tensor& right, const Tensor& table,
                          int32_t status, uint64_t allowance = PENTA_ML_MAX_TENSOR_BYTES) {
    penta_ml_tensor_v1* output = left.get();
    Error error{};
    expect(algebraApi->product(left.get(), right.get(), table.get(), allowance, &output,
                              error.data(), error.size()) == status && !output && error[0],
           "The algebra product did not report a specific error and clear its result");
}

template<class Scalar>
void checkAlgebraOn(penta_ml_device_v1 device, uint32_t dtype, double tolerance) {
    // A rational, asymmetric table with last index varying fastest.
    const std::vector<Scalar> coefficients{2, -1, 0, 3, 4, 1, -2, 2};
    const std::vector<Scalar> xs{1.25, static_cast<Scalar>(2.1), -3.125, static_cast<Scalar>(0.57)};
    const std::vector<Scalar> y{static_cast<Scalar>(-1.3), static_cast<Scalar>(3.03)};
    const std::vector<Scalar> upstream{1.25, -2, 2, 3};
    auto table = upload<Scalar>({2, 2, 2}, dtype, coefficients, device);
    const auto samples = upload<Scalar>({2, 2}, dtype, xs, device);
    const auto shared = upload<Scalar>({2}, dtype, y, device);
    const auto xLeaf = snapshot(samples, true);
    const auto yLeaf = snapshot(shared, true);
    const auto g = upload<Scalar>({2, 2}, dtype, upstream, device);

    const auto ij = algebraProduct(upload<Scalar>({2}, dtype, {1, 0}, device),
                                  upload<Scalar>({2}, dtype, {0, 1}, device), table);
    const auto ji = algebraProduct(upload<Scalar>({2}, dtype, {0, 1}, device),
                                  upload<Scalar>({2}, dtype, {1, 0}, device), table);
    expect(download<Scalar>(ij) == std::vector<Scalar>{0, 3} &&
               download<Scalar>(ji) == std::vector<Scalar>{4, 1},
           "The ordered product swapped or confused basis coordinates");

    auto z = algebraProduct(xLeaf, yLeaf, table);
    const auto layout = describe(z);
    expect(layout.rank == 2 && layout.shape[0] == 2 && layout.shape[1] == 2 &&
               layout.dtype == dtype && layout.device.kind == device.kind &&
               layout.device.index == device.index,
           "The algebra contraction returned the wrong descriptor");
    const auto observed = download<Scalar>(z);
    auto weighted = execute(request(PENTA_ML_MULTIPLY), z, &g);
    const auto objective = execute(request(PENTA_ML_SUM), weighted);
    // The scope of the owning handles is shorter than the backward graph.
    table.reset();
    z.reset();
    weighted.reset();
    const auto gradients = differentiate(objective, {xLeaf.get(), yLeaf.get()});
    const auto observedX = download<Scalar>(gradients[0]);
    const auto observedY = download<Scalar>(gradients[1]);

    std::array<double, 4> direct{}, expectedX{};
    std::array<double, 2> expectedY{};
    for (std::size_t sample = 0; sample < 2; ++sample) {
        for (std::size_t i = 0; i < 2; ++i) {
            for (std::size_t j = 0; j < 2; ++j) {
                for (std::size_t k = 0; k < 2; ++k) {
                    const double c = coefficients[4 * i + 2 * j + k];
                    direct[2 * sample + k] += static_cast<double>(xs[2 * sample + i]) * y[j] * c;
                    expectedX[2 * sample + i] += y[j] * c * upstream[2 * sample + k];
                    expectedY[j] += xs[2 * sample + i] * c * upstream[2 * sample + k];
                }
            }
        }
    }
    double maxError = 0;
    for (std::size_t i = 0; i < direct.size(); ++i) {
        close(observed.at(i), direct[i], tolerance, "The mixed-coordinate product is incorrect");
        close(observedX.at(i), expectedX[i], tolerance, "The left-coordinate gradient is incorrect");
        maxError = std::max({maxError, std::abs(observed.at(i) - direct[i]),
                             std::abs(observedX.at(i) - expectedX[i])});
    }
    for (std::size_t i = 0; i < expectedY.size(); ++i) {
        close(observedY.at(i), expectedY[i], tolerance, "The right gradient did not sum broadcast samples");
        maxError = std::max(maxError, std::abs(observedY.at(i) - expectedY[i]));
    }
    std::cout << (device.kind == PENTA_ML_CUDA ? "CUDA" : "CPU")
              << " ordered product and reverse gradients, float" << 8 * sizeof(Scalar)
              << ": maximum absolute error " << maxError << " (tolerance " << tolerance << ")\n";
}

void algebraOn(penta_ml_device_v1 device) {
    expect(algebraApi && algebraApi->struct_size == sizeof(*algebraApi) &&
               algebraApi->abi_version == PENTA_ML_ALGEBRA_ABI_V1 &&
               (api->capabilities & PENTA_ML_CAP_ALGEBRA) && algebraApi->product &&
               penta_ml_query_algebra_v1(PENTA_ML_ALGEBRA_ABI_V1 + 1) == nullptr,
           "The optional ordered-product ABI is invalid");
    checkAlgebraOn<float>(device, PENTA_ML_F32, 2e-5);
    checkAlgebraOn<double>(device, PENTA_ML_F64, 1e-12);

    const auto table = upload<double>({2, 2, 2}, PENTA_ML_F64, {2, -1, 0, 3, 4, 1, -2, 2}, device);
    const auto left = upload<double>({2, 1, 2}, PENTA_ML_F64, {1, 0, 0, 1}, device);
    const auto right = upload<double>({1, 3, 2}, PENTA_ML_F64, {1, 0, 0, 1, 1, 1}, device);
    const auto product = algebraProduct(left, right, table);
    const auto shape = describe(product);
    expect(shape.rank == 3 && shape.shape[0] == 2 && shape.shape[1] == 3 && shape.shape[2] == 2 &&
               download<double>(product) == std::vector<double>{2, -1, 0, 3, 2, 2, 4, 1, -2, 2, 2, 3},
           "The provider did not broadcast both leading axes");
    const auto empty = algebraProduct(upload<double>({0, 2}, PENTA_ML_F64, {}, device),
                                      upload<double>({2}, PENTA_ML_F64, {1, 0}, device), table);
    const auto emptyShape = describe(empty);
    expect(emptyShape.rank == 2 && emptyShape.shape[0] == 0 && emptyShape.shape[1] == 2 &&
               emptyShape.byte_count == 0, "The algebra contraction changed an empty batch");
    const auto highRank = upload<double>({1, 1, 1, 1, 1, 1, 1, 1, 2}, PENTA_ML_F64, {1, 0}, device);
    expect(describe(algebraProduct(highRank, highRank, table)).rank == PENTA_ML_MAX_RANK,
           "An internal outer-product dimension reduced the supported input rank");

    expectAlgebraFailure(left, right, table, PENTA_ML_ERROR_LIMIT, shape.byte_count);
    // Recording has a stricter allowance than the same forward contraction.
    const auto forwardAllowance = 5 * shape.byte_count;
    const auto leftLeaf = snapshot(left, true);
    expectAlgebraFailure(leftLeaf, right, table, PENTA_ML_ERROR_LIMIT, forwardAllowance);
    penta_ml_tensor_v1* limited = nullptr;
    Error error{};
    check(algebraApi->product(left.get(), right.get(), table.get(), forwardAllowance,
                             &limited, error.data(), error.size()), error);
    const Tensor limitedProduct(limited);
    expect(download<double>(limitedProduct) == download<double>(product),
           "The forward working-set allowance changed the algebra product");
    expectAlgebraFailure(left, right, table, PENTA_ML_ERROR_ARGUMENT, 0);
    expectAlgebraFailure(left, right, snapshot(table, true), PENTA_ML_ERROR_ARGUMENT);
    expectAlgebraFailure(left, upload<double>({3, 2, 2}, PENTA_ML_F64, std::vector<double>(12), device),
                         table, PENTA_ML_ERROR_ARGUMENT);
    expectAlgebraFailure(left, upload<float>({2}, PENTA_ML_F32, {1, 0}, device),
                         table, PENTA_ML_ERROR_ARGUMENT);
    expectAlgebraFailure(left, right, upload<double>({2, 4}, PENTA_ML_F64, std::vector<double>(8), device),
                         PENTA_ML_ERROR_ARGUMENT);
    if (device.kind == PENTA_ML_CUDA)
        expectAlgebraFailure(left, right, transfer(table, cpu), PENTA_ML_ERROR_DEVICE);
}
