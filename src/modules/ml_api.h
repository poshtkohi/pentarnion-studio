#ifndef PENTA_ML_API_H
#define PENTA_ML_API_H

#include <stdint.h>

#if defined(_WIN32) && defined(PENTA_ML_PROVIDER_BUILD)
#define PENTA_ML_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) && !defined(_WIN32)
#define PENTA_ML_EXPORT __attribute__((visibility("default")))
#else
#define PENTA_ML_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PENTA_ML_ABI_V1 0x00010000u
/* One extra physical dimension is available for a logical tensor's basis. */
#define PENTA_ML_MAX_RANK 9u
#define PENTA_ML_AXIS_ALL UINT32_MAX
#define PENTA_ML_MAX_TENSOR_BYTES (UINT64_C(512) * UINT64_C(1024) * UINT64_C(1024))

#define PENTA_ML_CAP_TENSORS    (UINT64_C(1) << 0)
#define PENTA_ML_CAP_ARITHMETIC (UINT64_C(1) << 1)
#define PENTA_ML_CAP_MATMUL     (UINT64_C(1) << 2)
#define PENTA_ML_CAP_RESHAPE    (UINT64_C(1) << 3)
#define PENTA_ML_CAP_REDUCTION  (UINT64_C(1) << 4)
#define PENTA_ML_CAP_CUDA       (UINT64_C(1) << 5)
#define PENTA_ML_CAP_TRAINING   (UINT64_C(1) << 6)
#define PENTA_ML_CAP_ALGEBRA    (UINT64_C(1) << 7)
#define PENTA_ML_CAP_BASE (PENTA_ML_CAP_TENSORS | PENTA_ML_CAP_ARITHMETIC | \
    PENTA_ML_CAP_MATMUL | PENTA_ML_CAP_RESHAPE | PENTA_ML_CAP_REDUCTION)

enum penta_ml_status_v1 {
    PENTA_ML_OK = 0,
    PENTA_ML_ERROR_ARGUMENT = 1,
    PENTA_ML_ERROR_DEVICE = 2,
    PENTA_ML_ERROR_LIMIT = 3,
    PENTA_ML_ERROR_UNSUPPORTED = 4,
    PENTA_ML_ERROR_BACKEND = 5
};

enum penta_ml_dtype_v1 {
    PENTA_ML_F32 = 1,  /* native-endian IEEE binary32 */
    PENTA_ML_F64 = 2,  /* native-endian IEEE binary64 */
    PENTA_ML_I64 = 3,  /* native-endian two's complement */
    PENTA_ML_BOOL = 4  /* one byte per entry, restricted to 0 and 1 */
};

enum penta_ml_device_kind_v1 {
    PENTA_ML_CPU = 1,
    PENTA_ML_CUDA = 2,
    PENTA_ML_AUTO = 3
};

typedef struct penta_ml_device_v1 {
    uint32_t kind;
    int32_t index;
} penta_ml_device_v1;

enum penta_ml_operation_v1 {
    PENTA_ML_ADD = 1,
    PENTA_ML_MULTIPLY = 2,
    PENTA_ML_SCALE = 3,
    PENTA_ML_MATMUL = 4,
    PENTA_ML_RESHAPE = 5,
    PENTA_ML_SUM = 6,
    PENTA_ML_MEAN = 7,
    PENTA_ML_SUBTRACT = 8,
    PENTA_ML_TANH = 9,
    PENTA_ML_RELU = 10,
    PENTA_ML_MSE = 11,
    PENTA_ML_BCE_LOGITS = 12,
    PENTA_ML_MAE = 13,
    PENTA_ML_BINARY_ACCURACY = 14
};

typedef struct penta_ml_tensor_v1 penta_ml_tensor_v1;

/* Rank zero is a scalar. All sizes are concrete including zero extents, and
 * byte_count describes host-contiguous, row-major storage with no padding.
 * AUTO is an input request. A returned descriptor always gives its device. */
typedef struct penta_ml_tensor_desc_v1 {
    uint32_t struct_size, dtype, rank, reserved;
    penta_ml_device_v1 device;
    uint64_t shape[PENTA_ML_MAX_RANK], byte_count;
} penta_ml_tensor_desc_v1;

typedef struct penta_ml_request_v1 {
    uint32_t struct_size, operation, rank, axis, keep_dimension, reserved[3];
    uint64_t shape[PENTA_ML_MAX_RANK], max_bytes;
    double scalar;
} penta_ml_request_v1;

/* All result handles are immutable and provider-owned. Each successful
 * create/transfer/execute returns a new owning reference; release each once
 * with the same API. A failed call never transfers a handle. The caller
 * holds all inputs live until return. The provider copies import data
 * before returning. Export is synchronous. sync waits for device work.
 *
 * Caller and provider do not share C++ objects, exceptions or allocators.
 * Error buffers are optional and NUL-terminated when capacity is nonzero.
 * AUTO prefers usable CUDA device zero and otherwise selects CPU.
 * CPU/AUTO require index zero. Explicit CUDA never falls back.
 *
 * Binary arithmetic uses matching dtype and resolved devices. The numeric
 * operations require floating point tensors. A reduction axis is zero-based
 * at the ABI. PENTA_ML_AXIS_ALL reduces every physical axis. MATMUL requires
 * at least two dimensions per operand and broadcasts their batch prefixes.
 * A zero max_bytes is invalid; the provider also imposes a hard ceiling. */
typedef struct penta_ml_api_v1 {
    uint32_t struct_size, abi_version;
    uint64_t capabilities;
    const char* backend;
    int32_t (*devices)(uint32_t* cuda_count, char* error, uint64_t capacity);
    int32_t (*create)(const penta_ml_tensor_desc_v1*, const void* data, uint64_t bytes,
                     uint64_t max_bytes, penta_ml_tensor_v1** result, char*, uint64_t);
    int32_t (*describe)(const penta_ml_tensor_v1*, penta_ml_tensor_desc_v1*, char*, uint64_t);
    int32_t (*copy_to_host)(const penta_ml_tensor_v1*, void* data, uint64_t bytes, char*, uint64_t);
    int32_t (*transfer)(const penta_ml_tensor_v1*, penta_ml_device_v1, uint64_t max_bytes,
                       penta_ml_tensor_v1** result, char*, uint64_t);
    int32_t (*execute)(const penta_ml_request_v1*, const penta_ml_tensor_v1* left,
                      const penta_ml_tensor_v1* right, penta_ml_tensor_v1** result, char*, uint64_t);
    int32_t (*sync)(const penta_ml_tensor_v1*, char*, uint64_t);
    void (*release)(penta_ml_tensor_v1*);
} penta_ml_api_v1;

typedef const penta_ml_api_v1* (*penta_ml_query_function_v1)(uint32_t abi_version);
PENTA_ML_EXPORT const penta_ml_api_v1* penta_ml_query_v1(uint32_t abi_version);


/* Load separately from the tensor ABI. A tensor-only provider need not export
 * this table. New execute opcodes require PENTA_ML_CAP_TRAINING. */
#define PENTA_ML_TRAINING_ABI_V1 0x00010000u
#define PENTA_ML_MAX_GRADIENTS 1024u

enum penta_ml_optimizer_v1 {
    PENTA_ML_SGD = 1,
    PENTA_ML_ADAM = 2
};

typedef struct penta_ml_update_v1 {
    uint32_t struct_size, optimizer, reserved[2];
    uint64_t step, max_bytes;
    double learning_rate, beta1, beta2, epsilon, momentum;
} penta_ml_update_v1;

/* Existing release() owns every non-null output handle. Operations neither
 * change the input handles nor retain caller memory. An operation only
 * records gradients when at least one operand came from a recorded graph.
 * snapshot(..., 1) creates an independent floating differentiation leaf.
 * snapshot(..., 0) copies and detaches an immutable tensor. grad accepts one
 * floating scalar loss and distinct leaf handles; unused gradients are NULL.
 * Call grad once per forward graph and create fresh leaves for another call.
 * Rows are zero-based and select along the first dimension.
 *
 * update is functional. It publishes all output handles together on success.
 * Use step=1 and NULL state for a fresh optimiser. SGD only uses first state
 * for momentum; Adam uses both. The caller owns persistent steps and states.
 * finite returns an argument error when a floating tensor is nonfinite. */
typedef struct penta_ml_training_api_v1 {
    uint32_t struct_size, abi_version;
    int32_t (*snapshot)(const penta_ml_tensor_v1*, uint32_t requires_grad, uint64_t max_bytes,
                        penta_ml_tensor_v1** result, char*, uint64_t);
    int32_t (*grad)(const penta_ml_tensor_v1* loss, const penta_ml_tensor_v1* const* leaves,
                    uint64_t count, uint64_t max_bytes, penta_ml_tensor_v1** gradients,
                    char*, uint64_t);
    int32_t (*rows)(const penta_ml_tensor_v1*, const uint64_t* zero_based_rows, uint64_t count,
                    uint64_t max_bytes, penta_ml_tensor_v1** result, char*, uint64_t);
    int32_t (*update)(const penta_ml_update_v1*, const penta_ml_tensor_v1* weights,
                      const penta_ml_tensor_v1* gradient, const penta_ml_tensor_v1* state1,
                      const penta_ml_tensor_v1* state2, penta_ml_tensor_v1** next_weights,
                      penta_ml_tensor_v1** next_state1, penta_ml_tensor_v1** next_state2,
                      char*, uint64_t);
    int32_t (*finite)(const penta_ml_tensor_v1*, char*, uint64_t);
} penta_ml_training_api_v1;

typedef const penta_ml_training_api_v1* (*penta_ml_query_training_function_v1)(uint32_t abi_version);
PENTA_ML_EXPORT const penta_ml_training_api_v1* penta_ml_query_training_v1(uint32_t abi_version);

/* Optional and independent of the base and training ABI tables. The two
 * floating operands have a common, positive last-axis dimension n. Only
 * their leading sample axes broadcast. The immutable, unrecorded table has
 * contiguous physical shape [n,n,n] with the output index varying fastest:
 * z[...,k] = sum(i,j) x[...,i] y[...,j] table[i,j,k].
 * All three tensors use identical dtypes and resolved devices. The result
 * preserves recorded graphs and is released via the base API. max_bytes
 * bounds the result and the contraction working set, including backward
 * intermediates when recording. Existing input storage is already charged
 * to the provider's live tensor budget. */
#define PENTA_ML_ALGEBRA_ABI_V1 0x00010000u
typedef struct penta_ml_algebra_api_v1 {
    uint32_t struct_size, abi_version;
    int32_t (*product)(const penta_ml_tensor_v1* x, const penta_ml_tensor_v1* y,
                       const penta_ml_tensor_v1* table, uint64_t max_bytes,
                       penta_ml_tensor_v1** result, char*, uint64_t);
} penta_ml_algebra_api_v1;

typedef const penta_ml_algebra_api_v1* (*penta_ml_query_algebra_function_v1)(uint32_t abi_version);
PENTA_ML_EXPORT const penta_ml_algebra_api_v1* penta_ml_query_algebra_v1(uint32_t abi_version);
#ifdef __cplusplus
}
#endif
#endif
