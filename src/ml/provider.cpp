#include "../modules/ml_api.h"

#include <ATen/ATen.h>
#include <ATen/Parallel.h>
#include <ATen/core/grad_mode.h>
#include <c10/core/AutogradState.h>
#include <torch/csrc/autograd/autograd.h>
#if PENTA_ML_ENABLE_CUDA
#include <torch/cuda.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {
static_assert(sizeof(bool) == 1 && sizeof(float) == 4 && sizeof(double) == 8);
static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559);
constexpr uint64_t totalLimit = UINT64_C(1024) * 1024 * 1024;
std::atomic<uint64_t> liveBytes{0};

class Failure final : public std::runtime_error {
public:
    Failure(int32_t status, const char* message) : std::runtime_error(message), status(status) {}
    int32_t status;
};

[[noreturn]] void fail(int32_t status, const char* message) {
    throw Failure(status, message);
}

class Reservation final {
public:
    explicit Reservation(uint64_t bytes) : bytes_(bytes) {
        auto used = liveBytes.load(std::memory_order_relaxed);
        do {
            if (bytes > totalLimit - used) {
                fail(PENTA_ML_ERROR_LIMIT, "The ML provider's live tensor and staging allowance is exhausted.");
            }
        } while (!liveBytes.compare_exchange_weak(used, used + bytes, std::memory_order_relaxed));
    }

    Reservation(const Reservation&) = delete;
    Reservation& operator=(const Reservation&) = delete;
    Reservation(Reservation&& other) noexcept : bytes_(std::exchange(other.bytes_, 0)) {}
    ~Reservation() { liveBytes.fetch_sub(bytes_, std::memory_order_relaxed); }

private:
    uint64_t bytes_;
};

// ATen saves input storage for reverse-mode operations. Retain its allocation
// charge as long as an output graph can still reach the storage.
struct GraphStorage final {
    GraphStorage(uint64_t bytes, std::shared_ptr<const GraphStorage> a,
                 std::shared_ptr<const GraphStorage> b,
                 std::shared_ptr<const GraphStorage> c)
        : reservation(bytes), parents{std::move(a), std::move(b), std::move(c)} {
        for (const auto& parent : parents) {
            if (parent) depth = std::max(depth, parent->depth + 1);
        }
        if (depth > 512) fail(PENTA_ML_ERROR_LIMIT, "The ML differentiation graph is too deep.");
    }

    Reservation reservation;
    std::array<std::shared_ptr<const GraphStorage>, 3> parents;
    int depth = 1;
};
} // namespace

struct penta_ml_tensor_v1 {
    penta_ml_tensor_v1(std::shared_ptr<const GraphStorage> storage, at::Tensor value,
                      penta_ml_tensor_desc_v1 description)
        : storage(std::move(storage)), value(std::move(value)), description(description) {}

    std::shared_ptr<const GraphStorage> storage;
    at::Tensor value;
    penta_ml_tensor_desc_v1 description;
};

namespace {
using Shape = std::vector<int64_t>;

void writeError(std::string_view message, char* buffer, uint64_t capacity) noexcept {
    if (!buffer || !capacity) return;
    const auto count = static_cast<std::size_t>(std::min<uint64_t>(message.size(), capacity - 1));
    if (count) std::memcpy(buffer, message.data(), count);
    buffer[count] = '\0';
}

template<class Function>
int32_t guarded(Function&& function, char* error, uint64_t capacity) noexcept {
    writeError({}, error, capacity);
    try {
        function();
        return PENTA_ML_OK;
    } catch (const Failure& e) {
        writeError(e.what(), error, capacity);
        return e.status;
    } catch (const c10::Error& e) {
        writeError(e.what_without_backtrace(), error, capacity);
        return PENTA_ML_ERROR_BACKEND;
    } catch (const std::bad_alloc&) {
        writeError("There is insufficient memory for this ML tensor.", error, capacity);
        return PENTA_ML_ERROR_LIMIT;
    } catch (const std::exception& e) {
        writeError(e.what(), error, capacity);
        return PENTA_ML_ERROR_BACKEND;
    } catch (...) {
        writeError("LibTorch failed without an error message.", error, capacity);
        return PENTA_ML_ERROR_BACKEND;
    }
}

void configureExecution() {
    static std::once_flag once;
    std::call_once(once, [] {
        // Studio admits the request on its shared CPU budget before calling us.
        // A private LibTorch provider must never add another CPU worker pool.
        at::set_num_threads(1);
        at::set_num_interop_threads(1);
    });
    // ATen initializes thread-local OpenMP/MKL state lazily on caller threads.
    at::init_num_threads();
}

uint32_t cudaCount() {
#if PENTA_ML_ENABLE_CUDA
    const auto count = torch::cuda::device_count();
    return count > 0 ? static_cast<uint32_t>(count) : 0;
#else
    return 0;
#endif
}

penta_ml_device_v1 resolveDevice(penta_ml_device_v1 requested) {
    if (requested.kind == PENTA_ML_CPU || requested.kind == PENTA_ML_AUTO) {
        if (requested.index != 0) {
            fail(PENTA_ML_ERROR_DEVICE, "CPU and auto device requests must use index zero.");
        }
        if (requested.kind == PENTA_ML_AUTO && cudaCount() != 0) return {PENTA_ML_CUDA, 0};
        return {PENTA_ML_CPU, 0};
    }
    if (requested.kind != PENTA_ML_CUDA || requested.index < 0) {
        fail(PENTA_ML_ERROR_DEVICE, "Choose cpu, auto, or cuda with a nonnegative device index.");
    }
#if PENTA_ML_ENABLE_CUDA
    if (static_cast<uint32_t>(requested.index) >= cudaCount()) {
        fail(PENTA_ML_ERROR_DEVICE, "The explicitly requested CUDA device is unavailable.");
    }
#else
    fail(PENTA_ML_ERROR_DEVICE, "This is the CPU-only ML provider and cannot execute on CUDA.");
#endif
    return requested;
}

at::Device torchDevice(penta_ml_device_v1 device) {
    if (device.kind == PENTA_ML_CUDA) {
        return at::Device(at::kCUDA, static_cast<c10::DeviceIndex>(device.index));
    }
    return at::Device(at::kCPU);
}

bool sameDevice(penta_ml_device_v1 a, penta_ml_device_v1 b) noexcept {
    return a.kind == b.kind && a.index == b.index;
}

std::size_t dtypeSize(uint32_t dtype) {
    switch (dtype) {
    case PENTA_ML_F32: return 4;
    case PENTA_ML_F64:
    case PENTA_ML_I64: return 8;
    case PENTA_ML_BOOL: return 1;
    default: fail(PENTA_ML_ERROR_UNSUPPORTED, "The ML tensor dtype is unsupported.");
    }
}

at::ScalarType torchType(uint32_t dtype) {
    switch (dtype) {
    case PENTA_ML_F32: return at::kFloat;
    case PENTA_ML_F64: return at::kDouble;
    case PENTA_ML_I64: return at::kLong;
    case PENTA_ML_BOOL: return at::kBool;
    default: fail(PENTA_ML_ERROR_UNSUPPORTED, "The ML tensor dtype is unsupported.");
    }
}

bool isFloat(uint32_t dtype) noexcept {
    return dtype == PENTA_ML_F32 || dtype == PENTA_ML_F64;
}

Shape readShape(uint32_t rank, const uint64_t* extents) {
    if (rank > PENTA_ML_MAX_RANK) {
        fail(PENTA_ML_ERROR_LIMIT, "ML tensor rank exceeds the provider limit.");
    }
    Shape shape;
    shape.reserve(rank);
    for (uint32_t i = 0; i < rank; ++i) {
        if (extents[i] > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
            fail(PENTA_ML_ERROR_LIMIT, "An ML tensor extent is too large.");
        }
        shape.push_back(static_cast<int64_t>(extents[i]));
    }
    return shape;
}

uint64_t checkedByteCount(const Shape& shape, uint32_t dtype, uint64_t maxBytes) {
    if (!maxBytes) fail(PENTA_ML_ERROR_ARGUMENT, "An ML byte allowance must be positive.");
    maxBytes = std::min<uint64_t>(maxBytes, PENTA_ML_MAX_TENSOR_BYTES);
    if (shape.size() > PENTA_ML_MAX_RANK) {
        fail(PENTA_ML_ERROR_LIMIT, "ML tensor rank exceeds the provider limit.");
    }
    // Check the potential contiguous stride product even for empty tensors.
    uint64_t span = 1;
    bool empty = false;
    for (const auto n : shape) {
        if (n < 0) fail(PENTA_ML_ERROR_ARGUMENT, "ML tensors require concrete nonnegative extents.");
        if (!n) {
            empty = true;
            continue;
        }
        if (static_cast<uint64_t>(n) > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) / span) {
            fail(PENTA_ML_ERROR_LIMIT, "ML tensor shape or stride product overflows.");
        }
        span *= static_cast<uint64_t>(n);
    }
    const auto width = dtypeSize(dtype);
    if (empty) return 0;
    if (span > maxBytes / width) {
        fail(PENTA_ML_ERROR_LIMIT, "ML tensor exceeds the checked allocation allowance.");
    }
    return span * width;
}

penta_ml_tensor_desc_v1 descriptor(const Shape& shape, uint32_t dtype, penta_ml_device_v1 device,
                                   uint64_t bytes) {
    penta_ml_tensor_desc_v1 desc{};
    desc.struct_size = sizeof(desc);
    desc.dtype = dtype;
    desc.rank = static_cast<uint32_t>(shape.size());
    desc.device = device;
    for (std::size_t i = 0; i < shape.size(); ++i) desc.shape[i] = static_cast<uint64_t>(shape[i]);
    desc.byte_count = bytes;
    return desc;
}

void checkTensor(const at::Tensor& value, const penta_ml_tensor_desc_v1& desc) {
    const auto shape = readShape(desc.rank, desc.shape);
    if (!value.is_contiguous() || value.sizes().vec() != shape ||
        value.scalar_type() != torchType(desc.dtype) || value.device() != torchDevice(desc.device)) {
        fail(PENTA_ML_ERROR_BACKEND, "LibTorch produced an unexpected device, dtype or contiguous shape.");
    }
}

template<class Function>
void makeHandle(penta_ml_tensor_v1** result, const penta_ml_tensor_desc_v1& desc, Function&& operation,
                const penta_ml_tensor_v1* a = nullptr, const penta_ml_tensor_v1* b = nullptr,
                uint64_t savedBytes = 0, const penta_ml_tensor_v1* c = nullptr) {
    auto storage = std::make_shared<GraphStorage>(desc.byte_count + savedBytes,
        a ? a->storage : nullptr, b ? b->storage : nullptr, c ? c->storage : nullptr);
    auto value = operation();
    checkTensor(value, desc);
    *result = new penta_ml_tensor_v1(std::move(storage), std::move(value), desc);
}

Shape broadcast(const Shape& a, const Shape& b) {
    Shape result(std::max(a.size(), b.size()));
    const auto rank = result.size();
    for (std::size_t fromEnd = 0; fromEnd < rank; ++fromEnd) {
        const auto lhs = fromEnd < a.size() ? a[a.size() - 1 - fromEnd] : 1;
        const auto rhs = fromEnd < b.size() ? b[b.size() - 1 - fromEnd] : 1;
        if (lhs != rhs && lhs != 1 && rhs != 1) {
            fail(PENTA_ML_ERROR_ARGUMENT, "ML tensor extents are not broadcast-compatible.");
        }
        result[rank - 1 - fromEnd] = lhs == 1 ? rhs : lhs;
    }
    return result;
}

int32_t devices(uint32_t* count, char* error, uint64_t capacity) noexcept {
    return guarded([&] {
        if (!count) fail(PENTA_ML_ERROR_ARGUMENT, "A CUDA device count output is required.");
        *count = 0;
        *count = cudaCount();
    }, error, capacity);
}

int32_t create(const penta_ml_tensor_desc_v1* request, const void* data, uint64_t bytes,
               uint64_t maxBytes, penta_ml_tensor_v1** result, char* error, uint64_t capacity) noexcept {
    if (result) *result = nullptr;
    return guarded([&] {
        if (!request || request->struct_size < sizeof(*request) || !result) {
            fail(PENTA_ML_ERROR_ARGUMENT, "An ML tensor descriptor and result handle are required.");
        }
        const auto shape = readShape(request->rank, request->shape);
        if (bytes != checkedByteCount(shape, request->dtype, maxBytes) ||
            bytes != request->byte_count || (bytes && !data)) {
            fail(PENTA_ML_ERROR_ARGUMENT, "Input byte count does not match the contiguous ML tensor descriptor.");
        }
        if (request->dtype == PENTA_ML_BOOL && bytes) {
            const auto* begin = static_cast<const uint8_t*>(data);
            if (std::any_of(begin, begin + bytes, [](uint8_t entry) { return entry > 1; })) {
                fail(PENTA_ML_ERROR_ARGUMENT, "ML boolean buffers only accept bytes zero and one.");
            }
        }
        const auto device = resolveDevice(request->device);
        configureExecution();
        at::NoGradGuard noGrad;
        makeHandle(result, descriptor(shape, request->dtype, device, bytes), [&] {
            Reservation scratch(device.kind == PENTA_ML_CUDA ? bytes : 0);
            auto value = at::empty(shape, at::TensorOptions().dtype(torchType(request->dtype)).device(at::kCPU));
            if (bytes) std::memcpy(value.data_ptr(), data, static_cast<std::size_t>(bytes));
            if (device.kind == PENTA_ML_CUDA) return value.to(torchDevice(device), value.scalar_type(), false, false);
            return value;
        });
    }, error, capacity);
}

int32_t describe(const penta_ml_tensor_v1* tensor, penta_ml_tensor_desc_v1* desc,
                 char* error, uint64_t capacity) noexcept {
    return guarded([&] {
        if (!tensor || !desc || desc->struct_size < sizeof(*desc)) {
            fail(PENTA_ML_ERROR_ARGUMENT, "A live handle and sized ML descriptor are required.");
        }
        *desc = tensor->description;
    }, error, capacity);
}

int32_t copyToHost(const penta_ml_tensor_v1* tensor, void* buffer, uint64_t bytes,
                   char* error, uint64_t capacity) noexcept {
    return guarded([&] {
        if (!tensor || bytes != tensor->description.byte_count || (bytes && !buffer)) {
            fail(PENTA_ML_ERROR_ARGUMENT, "Output byte count does not match the live ML tensor.");
        }
        if (!bytes) return;
        configureExecution();
        at::NoGradGuard noGrad;
        Reservation scratch(tensor->description.device.kind == PENTA_ML_CUDA ? bytes : 0);
        const auto host = tensor->value.to(at::Device(at::kCPU), tensor->value.scalar_type(), false, false);
        std::memcpy(buffer, host.data_ptr(), static_cast<std::size_t>(bytes));
    }, error, capacity);
}

int32_t transfer(const penta_ml_tensor_v1* tensor, penta_ml_device_v1 request, uint64_t maxBytes,
                 penta_ml_tensor_v1** result, char* error, uint64_t capacity) noexcept {
    if (result) *result = nullptr;
    return guarded([&] {
        if (!tensor || !result) fail(PENTA_ML_ERROR_ARGUMENT, "A tensor and result handle are required.");
        const auto device = resolveDevice(request);
        const auto& original = tensor->description;
        const auto shape = readShape(original.rank, original.shape);
        const auto bytes = checkedByteCount(shape, original.dtype, maxBytes);
        configureExecution();
        at::NoGradGuard noGrad;
        makeHandle(result, descriptor(shape, original.dtype, device, bytes), [&] {
            return tensor->value.detach().to(torchDevice(device), tensor->value.scalar_type(), false, false);
        });
    }, error, capacity);
}

struct OperationShape {
    Shape shape;
    uint64_t scratch = 0;
};

OperationShape plan(const penta_ml_request_v1& request, const penta_ml_tensor_v1& left,
                    const penta_ml_tensor_v1* right) {
    const auto& desc = left.description;
    const auto a = readShape(desc.rank, desc.shape);
    const auto op = request.operation;
    const bool loss = op == PENTA_ML_MSE || op == PENTA_ML_BCE_LOGITS ||
                      op == PENTA_ML_MAE || op == PENTA_ML_BINARY_ACCURACY;
    const bool binary = op == PENTA_ML_ADD || op == PENTA_ML_SUBTRACT ||
                        op == PENTA_ML_MULTIPLY || op == PENTA_ML_MATMUL || loss;
    if (binary != static_cast<bool>(right)) {
        fail(PENTA_ML_ERROR_ARGUMENT, "The number of operands does not match this ML operation.");
    }
    if (right && !sameDevice(desc.device, right->description.device)) {
        fail(PENTA_ML_ERROR_DEVICE, "ML operands use different devices. Transfer them explicitly first.");
    }
    if (right && desc.dtype != right->description.dtype) {
        fail(PENTA_ML_ERROR_ARGUMENT, "ML operands use different dtypes. Convert them explicitly first.");
    }
    if (op == PENTA_ML_RESHAPE) {
        auto shape = readShape(request.rank, request.shape);
        if (checkedByteCount(shape, desc.dtype, request.max_bytes) != desc.byte_count) {
            fail(PENTA_ML_ERROR_ARGUMENT, "ML reshape must preserve the number of entries.");
        }
        return {std::move(shape)};
    }
    if (!isFloat(desc.dtype)) {
        fail(PENTA_ML_ERROR_UNSUPPORTED, "This ML operation requires float32 or float64. Int64 and bool support storage, transfer and reshape.");
    }
    if (binary) {
        const auto& d = right->description;
        const auto b = readShape(d.rank, d.shape);
        if (loss) {
            if (a != b || desc.byte_count == 0) {
                fail(PENTA_ML_ERROR_ARGUMENT,
                     "An ML loss requires identical nonempty prediction and target shapes; broadcasting is forbidden.");
            }
            // BCE with logits and mean squared error may materialize
            // elementwise intermediates before reducing to one scalar.
            return {Shape{}, desc.byte_count * 4};
        }
        if (op != PENTA_ML_MATMUL) return {broadcast(a, b)};
        if (a.size() < 2 || b.size() < 2 || a.back() != b[b.size() - 2]) {
            fail(PENTA_ML_ERROR_ARGUMENT, "ML matrix multiplication requires matching inner matrix extents.");
        }
        auto prefix = broadcast(Shape(a.begin(), a.end() - 2), Shape(b.begin(), b.end() - 2));
        uint64_t scratch = 0;
        if (!prefix.empty()) {
            // ATen may materialize a broadcast operand when flattening a batch.
            // Bound both expanded operands before it can allocate that storage.
            const auto expanded = [&](const Shape& shape) {
                auto layout = prefix;
                layout.insert(layout.end(), shape.end() - 2, shape.end());
                return checkedByteCount(layout, desc.dtype, request.max_bytes);
            };
            scratch = expanded(a) + expanded(b);
        }
        prefix.push_back(a[a.size() - 2]);
        prefix.push_back(b.back());
        return {std::move(prefix), scratch};
    }
    if (op == PENTA_ML_TANH || op == PENTA_ML_RELU) return {a};
    if (op == PENTA_ML_SCALE) {
        if (!std::isfinite(request.scalar) ||
            (desc.dtype == PENTA_ML_F32 && std::abs(request.scalar) > std::numeric_limits<float>::max())) {
            fail(PENTA_ML_ERROR_ARGUMENT, "The ML scale is not finite in the tensor's floating dtype.");
        }
        return {a};
    }
    if (op != PENTA_ML_SUM && op != PENTA_ML_MEAN) {
        fail(PENTA_ML_ERROR_UNSUPPORTED, "This provider does not support the selected ML operation.");
    }
    if (request.keep_dimension > 1) {
        fail(PENTA_ML_ERROR_ARGUMENT, "Keep dimension must be zero or one.");
    }
    if (request.axis == PENTA_ML_AXIS_ALL) {
        if (op == PENTA_ML_MEAN && desc.byte_count == 0) {
            fail(PENTA_ML_ERROR_ARGUMENT, "The mean of an empty ML tensor is undefined.");
        }
        return {request.keep_dimension ? Shape(a.size(), 1) : Shape{}};
    }
    if (request.axis >= a.size()) {
        fail(PENTA_ML_ERROR_ARGUMENT, "The ML reduction axis is outside the tensor rank.");
    }
    if (op == PENTA_ML_MEAN && a[request.axis] == 0) {
        fail(PENTA_ML_ERROR_ARGUMENT, "The mean of an empty ML axis is undefined.");
    }
    auto shape = a;
    if (request.keep_dimension) shape[request.axis] = 1;
    else shape.erase(shape.begin() + request.axis);
    return {std::move(shape)};
}

at::Tensor perform(const penta_ml_request_v1& request, const at::Tensor& left,
                   const penta_ml_tensor_v1* right, const Shape& shape) {
    switch (request.operation) {
    case PENTA_ML_ADD: return at::add(left, right->value);
    case PENTA_ML_SUBTRACT: return at::sub(left, right->value);
    case PENTA_ML_TANH: return at::tanh(left);
    case PENTA_ML_RELU: return at::relu(left);
    case PENTA_ML_MSE: return at::mse_loss(left, right->value, at::Reduction::Mean);
    case PENTA_ML_MAE: return at::mean(at::abs(at::sub(left, right->value)));
    case PENTA_ML_BINARY_ACCURACY:
        if (!at::logical_or(at::eq(right->value, 0), at::eq(right->value, 1)).all().item<bool>()) {
            fail(PENTA_ML_ERROR_ARGUMENT, "Binary accuracy requires targets of zero or one.");
        }
        return at::mean(at::eq(at::ge(left, 0), at::eq(right->value, 1)).to(left.scalar_type()));
    case PENTA_ML_BCE_LOGITS:
        if (!at::logical_and(at::ge(right->value, 0), at::le(right->value, 1)).all().item<bool>()) {
            fail(PENTA_ML_ERROR_ARGUMENT, "Binary logit loss targets must lie between zero and one.");
        }
        return at::binary_cross_entropy_with_logits(left, right->value, {}, {}, at::Reduction::Mean);
    case PENTA_ML_MULTIPLY: return at::mul(left, right->value);
    case PENTA_ML_SCALE: return at::mul(left, request.scalar);
    case PENTA_ML_MATMUL: return at::matmul(left, right->value);
    case PENTA_ML_RESHAPE: return left.reshape(shape);
    case PENTA_ML_SUM:
    case PENTA_ML_MEAN: {
        const bool sum = request.operation == PENTA_ML_SUM;
        if (request.axis == PENTA_ML_AXIS_ALL) {
            const auto reduced = sum ? at::sum(left) : at::mean(left);
            return request.keep_dimension ? reduced.reshape(shape) : reduced;
        }
        const std::array<int64_t, 1> axes{request.axis};
        return sum ? at::sum(left, axes, request.keep_dimension != 0) :
                     at::mean(left, axes, request.keep_dimension != 0);
    }
    default: fail(PENTA_ML_ERROR_UNSUPPORTED, "This provider does not support the selected ML operation.");
    }
}

int32_t execute(const penta_ml_request_v1* request, const penta_ml_tensor_v1* left,
                const penta_ml_tensor_v1* right, penta_ml_tensor_v1** result,
                char* error, uint64_t capacity) noexcept {
    if (result) *result = nullptr;
    return guarded([&] {
        if (!request || request->struct_size < sizeof(*request) || !left || !result) {
            fail(PENTA_ML_ERROR_ARGUMENT, "An ML operation requires a sized request, operand and result handle.");
        }
        const auto planned = plan(*request, *left, right);
        const auto bytes = checkedByteCount(planned.shape, left->description.dtype, request->max_bytes);
        if (planned.scratch > request->max_bytes - bytes) {
            fail(PENTA_ML_ERROR_LIMIT, "Expanded ML operands and result exceed the checked operation allowance.");
        }
        configureExecution();
        const bool recording = left->value.requires_grad() || (right && right->value.requires_grad());
        if (recording && request->operation == PENTA_ML_BINARY_ACCURACY) {
            fail(PENTA_ML_ERROR_UNSUPPORTED, "Binary accuracy is an evaluation metric, not a differentiable loss.");
        }
        at::AutoGradMode gradMode(recording);
        Reservation scratch(recording ? 0 : planned.scratch);
        makeHandle(result, descriptor(planned.shape, left->description.dtype, left->description.device, bytes), [&] {
            return perform(*request, left->value, right, planned.shape).contiguous();
        }, recording ? left : nullptr, recording ? right : nullptr, recording ? planned.scratch : 0);
    }, error, capacity);
}

int32_t synchronize(const penta_ml_tensor_v1* tensor, char* error, uint64_t capacity) noexcept {
    return guarded([&] {
        if (!tensor) fail(PENTA_ML_ERROR_ARGUMENT, "An ML tensor is required to synchronize its device.");
#if PENTA_ML_ENABLE_CUDA
        if (tensor->description.device.kind == PENTA_ML_CUDA) {
            torch::cuda::synchronize(tensor->description.device.index);
        }
#endif
    }, error, capacity);
}

void release(penta_ml_tensor_v1* tensor) noexcept {
    delete tensor;
}

#include "training_provider.inc"
#include "algebra_provider.inc"

constexpr auto capabilities = PENTA_ML_CAP_BASE | PENTA_ML_CAP_TRAINING | PENTA_ML_CAP_ALGEBRA |
#if PENTA_ML_ENABLE_CUDA
    PENTA_ML_CAP_CUDA;
#else
    UINT64_C(0);
#endif
const penta_ml_api_v1 provider{
    sizeof(penta_ml_api_v1), PENTA_ML_ABI_V1, capabilities, PENTA_ML_BACKEND,
    devices, create, describe, copyToHost, transfer, execute, synchronize, release
};
} // namespace

extern "C" PENTA_ML_EXPORT const penta_ml_api_v1* penta_ml_query_v1(uint32_t abiVersion) {
    return abiVersion == PENTA_ML_ABI_V1 ? &provider : nullptr;
}

extern "C" PENTA_ML_EXPORT const penta_ml_training_api_v1* penta_ml_query_training_v1(uint32_t abiVersion) {
    return abiVersion == PENTA_ML_TRAINING_ABI_V1 ? &trainingProvider : nullptr;
}

extern "C" PENTA_ML_EXPORT const penta_ml_algebra_api_v1* penta_ml_query_algebra_v1(uint32_t abiVersion) {
    return abiVersion == PENTA_ML_ALGEBRA_ABI_V1 ? &algebraProvider : nullptr;
}
