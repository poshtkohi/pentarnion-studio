#ifndef PENTA_NATIVE_EXTENSION_H
#define PENTA_NATIVE_EXTENSION_H

#include <stdint.h>

#ifdef _WIN32
#define PENTA_NATIVE_EXTENSION_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define PENTA_NATIVE_EXTENSION_EXPORT __attribute__((visibility("default")))
#else
#define PENTA_NATIVE_EXTENSION_EXPORT
#endif

#define PENTA_NATIVE_EXTENSION_ABI_V1 UINT32_C(1)

#ifdef __cplusplus
extern "C" {
#endif

enum PentaNativeKind {
    PENTA_NATIVE_REAL = 1,
    PENTA_NATIVE_REAL_MATRIX = 2,
    PENTA_NATIVE_PENTARNION = 3,
    PENTA_NATIVE_PENTARNION_MATRIX = 4
};

/* Binary64 values in column-major order. Pack five consecutive coefficients
   (1, i, j, k, ell) per Pentarnion cell. Scalars have shape 1 by 1. */
typedef struct PentaNativeInput {
    uint32_t kind;
    uint64_t rows, columns, count;
    const double* data;
} PentaNativeInput;

/* The host supplies this storage. A zero dimension initially means the module
   supplies that dimension. Set the actual shape and count before success.
   Keep kind, capacity and data unchanged. No buffer ownership is transferred. */
typedef struct PentaNativeOutput {
    uint32_t kind;
    uint64_t rows, columns, count, capacity;
    double* data;
} PentaNativeOutput;

typedef struct PentaNativeCall {
    uint32_t struct_size, abi_version;
    double gamma;
    uint32_t input_count, output_count;
    const PentaNativeInput* inputs;
    PentaNativeOutput* outputs;
    char* diagnostic;
    uint64_t diagnostic_capacity;
} PentaNativeCall;

/* Return zero on success. On failure, report a short diagnostic as UTF-8.
   Do not retain pointers after the call or let C++ exceptions cross the ABI. */
typedef int32_t (*PentaNativeFunction)(PentaNativeCall*);

typedef struct PentaNativeExport {
    const char* name;
    uint32_t input_count, output_count;
    PentaNativeFunction invoke;
} PentaNativeExport;

typedef struct PentaNativeModule {
    uint32_t struct_size, abi_version;
    const char* package_id;
    const char* package_version;
    uint32_t export_count;
    const PentaNativeExport* exports;
} PentaNativeModule;

typedef const PentaNativeModule* (*PentaNativeQuery)(uint32_t requested_abi);

/* Supply a static module descriptor when requested_abi is supported. Return
   null for unknown versions. The descriptor and export table remain valid
   until the library is unloaded. */
PENTA_NATIVE_EXTENSION_EXPORT
const PentaNativeModule* penta_native_extension_query_v1(uint32_t requested_abi);

#ifdef __cplusplus
}
#endif

#endif
