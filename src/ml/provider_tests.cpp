#include "../modules/ml_api.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
constexpr penta_ml_device_v1 cpu{PENTA_ML_CPU, 0};
constexpr penta_ml_device_v1 cuda{PENTA_ML_CUDA, 0};
const auto* api = penta_ml_query_v1(PENTA_ML_ABI_V1);

struct Release {
    void operator()(penta_ml_tensor_v1* value) const { api->release(value); }
};
using Tensor = std::unique_ptr<penta_ml_tensor_v1, Release>;
using Error = std::array<char, 512>;

void expect(bool ok, std::string_view message) {
    if (!ok) throw std::runtime_error(std::string(message));
}

void check(int32_t status, const Error& error) {
    expect(status == PENTA_ML_OK, error.data());
}

template<class T>
Tensor upload(std::initializer_list<uint64_t> shape, uint32_t dtype, std::vector<T> values,
              penta_ml_device_v1 device = cpu) {
    penta_ml_tensor_desc_v1 request{};
    request.struct_size = sizeof(request);
    request.dtype = dtype;
    request.rank = static_cast<uint32_t>(shape.size());
    request.device = device;
    request.byte_count = values.size() * sizeof(T);
    std::copy(shape.begin(), shape.end(), request.shape);
    penta_ml_tensor_v1* output = nullptr;
    Error error{};
    check(api->create(&request, values.data(), request.byte_count, PENTA_ML_MAX_TENSOR_BYTES,
                      &output, error.data(), error.size()), error);
    expect(output != nullptr, "Upload did not return an owning handle");
    return Tensor(output);
}

penta_ml_tensor_desc_v1 describe(const Tensor& input) {
    penta_ml_tensor_desc_v1 desc{};
    desc.struct_size = sizeof(desc);
    Error error{};
    check(api->describe(input.get(), &desc, error.data(), error.size()), error);
    return desc;
}

template<class T>
std::vector<T> download(const Tensor& input) {
    const auto desc = describe(input);
    expect(desc.byte_count % sizeof(T) == 0, "Unexpected host byte size");
    std::vector<T> output(desc.byte_count / sizeof(T));
    Error error{};
    check(api->copy_to_host(input.get(), output.data(), desc.byte_count, error.data(), error.size()), error);
    return output;
}

penta_ml_request_v1 request(uint32_t operation) {
    penta_ml_request_v1 result{};
    result.struct_size = sizeof(result);
    result.operation = operation;
    result.axis = PENTA_ML_AXIS_ALL;
    result.max_bytes = PENTA_ML_MAX_TENSOR_BYTES;
    return result;
}

Tensor execute(const penta_ml_request_v1& operation, const Tensor& input,
               const Tensor* rhs = nullptr) {
    penta_ml_tensor_v1* output = nullptr;
    Error error{};
    check(api->execute(&operation, input.get(), rhs ? rhs->get() : nullptr, &output,
                       error.data(), error.size()), error);
    expect(output != nullptr, "Execution did not return an owning handle");
    return Tensor(output);
}

Tensor transfer(const Tensor& input, penta_ml_device_v1 device) {
    penta_ml_tensor_v1* output = nullptr;
    Error error{};
    check(api->transfer(input.get(), device, PENTA_ML_MAX_TENSOR_BYTES, &output, error.data(), error.size()), error);
    expect(output != nullptr, "Transfer did not return an owning handle");
    return Tensor(output);
}

void expectFailure(const penta_ml_request_v1& operation, const Tensor& input,
                   const Tensor& rhs, int32_t expected) {
    penta_ml_tensor_v1* output = input.get();
    Error error{};
    expect(api->execute(&operation, input.get(), rhs.get(), &output, error.data(), error.size()) == expected &&
               !output && error[0],
           "Operation failed to diagnose an error without transferring a handle");
}

std::vector<double> numeric(penta_ml_device_v1 device) {
    const auto matrix = upload<double>({2, 3}, PENTA_ML_F64, {1, 2, 4, 11, 13, 17}, device);
    const auto payload = download<double>(matrix);
    expect(payload == std::vector<double>{1, 2, 4, 11, 13, 17}, "Nonsymmetric matrix changed layout");
    const auto right = upload<double>({3, 2}, PENTA_ML_F64, {2, 3, 5, 7, 9, 11}, device);
    const auto product = execute(request(PENTA_ML_MATMUL), matrix, &right);
    const auto info = describe(product);
    expect(info.rank == 2 && info.shape[0] == 2 && info.shape[1] == 2 &&
               info.device.kind == device.kind && info.device.index == device.index,
           "Matmul changed the requested output device or shape");
    Error error{};
    check(api->sync(product.get(), error.data(), error.size()), error);
    expect(download<double>(product) == std::vector<double>{48, 61, 240, 311},
           "Matmul differs from hand-calculated nonsymmetric coordinates");

    const auto bias = upload<double>({3}, PENTA_ML_F64, {2, 3, 5}, device);
    const auto biased = execute(request(PENTA_ML_ADD), matrix, &bias);
    expect(download<double>(biased) == std::vector<double>{3, 5, 9, 13, 16, 22}, "Trailing bias broadcast is wrong");
    const auto scalar = upload<double>({}, PENTA_ML_F64, {2}, device);
    const auto multiplied = execute(request(PENTA_ML_MULTIPLY), matrix, &scalar);
    expect(download<double>(multiplied) == std::vector<double>{2, 4, 8, 22, 26, 34}, "Rank-zero scalar broadcast is wrong");

    const auto reduced = execute(request(PENTA_ML_SUM), matrix);
    expect(describe(reduced).rank == 0 && download<double>(reduced) == std::vector<double>{48},
           "All-axis sum did not produce the expected rank-zero scalar");
    auto mean = request(PENTA_ML_MEAN);
    mean.axis = 1;
    mean.keep_dimension = 1;
    const auto averages = execute(mean, matrix);
    const auto averagesInfo = describe(averages);
    const auto values = download<double>(averages);
    expect(averagesInfo.rank == 2 && averagesInfo.shape[0] == 2 && averagesInfo.shape[1] == 1 &&
               std::abs(values.at(0) - 7.0 / 3.0) < 1e-13 && std::abs(values.at(1) - 41.0 / 3.0) < 1e-13,
           "Axis mean or keep-dimension is wrong");

    const auto rankThree = upload<float>({2, 2, 3}, PENTA_ML_F32,
                                        {0, 1, 2, 10, 11, 12, 100, 101, 102, 110, 111, 112}, device);
    auto reshape = request(PENTA_ML_RESHAPE);
    reshape.rank = 2;
    reshape.shape[0] = 4;
    reshape.shape[1] = 3;
    const auto reshaped = execute(reshape, rankThree);
    expect(download<float>(reshaped) == std::vector<float>{0, 1, 2, 10, 11, 12, 100, 101, 102, 110, 111, 112},
           "Rank-three row-major reshape lost a coordinate");
    auto scale = request(PENTA_ML_SCALE);
    scale.scalar = 0.5;
    const auto scaled = execute(scale, reshaped);
    expect(describe(scaled).dtype == PENTA_ML_F32 && download<float>(scaled).at(10) == 55.5f,
           "Scaling changed a float32 coordinate or its dtype");
    const auto incompatible = upload<double>({2}, PENTA_ML_F64, {1, 2}, device);
    expectFailure(request(PENTA_ML_ADD), matrix, incompatible, PENTA_ML_ERROR_ARGUMENT);
    return download<double>(product);
}

void integralAndLimits(penta_ml_device_v1 device) {
    const std::vector<int64_t> values{std::numeric_limits<int64_t>::min(), 9007199254740993LL,
                                      std::numeric_limits<int64_t>::max()};
    const auto integer = upload<int64_t>({3, 1}, PENTA_ML_I64, values, device);
    const auto copy = transfer(integer, device);
    expect(download<int64_t>(copy) == values, "int64 bytes were narrowed");
    auto reshape = request(PENTA_ML_RESHAPE);
    reshape.rank = 1;
    reshape.shape[0] = 3;
    const auto reshaped = execute(reshape, integer);
    expect(download<int64_t>(reshaped) == values, "int64 reshape corrupted values");
    expectFailure(request(PENTA_ML_ADD), integer, copy, PENTA_ML_ERROR_UNSUPPORTED);

    const auto boolean = upload<uint8_t>({1, 3}, PENTA_ML_BOOL, {1, 0, 1}, device);
    expect(download<uint8_t>(boolean) == std::vector<uint8_t>{1, 0, 1}, "Boolean bytes changed");
    auto bytes = request(PENTA_ML_RESHAPE);
    bytes.rank = 1;
    bytes.shape[0] = 3;
    bytes.max_bytes = 1;
    Error error{};
    penta_ml_tensor_v1* output = integer.get();
    expect(api->execute(&bytes, integer.get(), nullptr, &output, error.data(), error.size()) ==
               PENTA_ML_ERROR_LIMIT && !output,
           "Allocation limit did not prevent publication of a result");

    const auto empty = upload<float>({0, 2}, PENTA_ML_F32, {}, device);
    const auto sum = execute(request(PENTA_ML_SUM), empty);
    expect(describe(sum).rank == 0 && download<float>(sum) == std::vector<float>{0}, "Empty tensor sum is wrong");
    expect(api->execute(&bytes, integer.get(), nullptr, nullptr, error.data(), error.size()) ==
               PENTA_ML_ERROR_ARGUMENT, "An absent output pointer is accepted");
}

#include "training_provider_tests.inc"
#include "algebra_provider_tests.inc"

int run(std::string_view mode) {
    expect(api && api->struct_size == sizeof(*api) && api->abi_version == PENTA_ML_ABI_V1 &&
               (api->capabilities & PENTA_ML_CAP_BASE) == PENTA_ML_CAP_BASE && api->backend &&
               !penta_ml_query_v1(PENTA_ML_ABI_V1 + 1), "LibTorch provider ABI is invalid");
    const auto cpuProduct = numeric(cpu);
    integralAndLimits(cpu);
    trainOn(cpu);
    algebraOn(cpu);

    Error error{};
    uint32_t count = 0;
    check(api->devices(&count, error.data(), error.size()), error);
    if (mode.empty()) {
        if (!(api->capabilities & PENTA_ML_CAP_CUDA)) {
            expect(count == 0, "CPU provider reported CUDA devices");
            const auto input = upload<float>({1}, PENTA_ML_F32, {4});
            penta_ml_tensor_v1* output = nullptr;
            expect(api->transfer(input.get(), cuda, PENTA_ML_MAX_TENSOR_BYTES, &output, error.data(), error.size()) ==
                       PENTA_ML_ERROR_DEVICE && !output,
                   "Explicit CUDA incorrectly fell back to CPU");
            const auto automatic = transfer(input, {PENTA_ML_AUTO, 0});
            expect(describe(automatic).device.kind == PENTA_ML_CPU, "CPU auto device mismatch");
        }
        std::cout << "CPU verified through " << api->backend << '\n';
        return 0;
    }
    if (!count || !(api->capabilities & PENTA_ML_CAP_CUDA)) {
        std::cout << "CUDA provider or hardware unavailable\n";
        return mode == "--cuda-optional" ? 77 : 1;
    }
    const auto gpuProduct = numeric(cuda);
    integralAndLimits(cuda);
    trainOn(cuda);
    algebraOn(cuda);
    for (std::size_t i = 0; i < cpuProduct.size(); ++i) {
        expect(std::abs(cpuProduct[i] - gpuProduct.at(i)) <= 1e-12, "CPU/CUDA float64 results disagree");
    }
    const auto host = upload<float>({1}, PENTA_ML_F32, {4});
    const auto gpu = transfer(host, {PENTA_ML_AUTO, 0});
    expect(describe(gpu).device.kind == PENTA_ML_CUDA, "Automatic CUDA silently fell back");
    expectFailure(request(PENTA_ML_ADD), host, gpu, PENTA_ML_ERROR_DEVICE);
    const auto restored = transfer(gpu, cpu);
    expect(download<float>(restored) == std::vector<float>{4}, "CUDA transfer returned the wrong value");
    std::cout << "CUDA device zero verified through " << api->backend << '\n';
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    try {
        return run(argc == 2 ? argv[1] : "");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
