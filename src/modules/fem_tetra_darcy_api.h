#ifndef PENTA_FEM_TETRA_DARCY_API_H
#define PENTA_FEM_TETRA_DARCY_API_H
#include "fem_tetra_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PENTA_FEM_TETRA_DARCY_ABI_V1 0x00010000u
typedef struct penta_fem_tetra_darcy_result_v1 {
    uint32_t struct_size;
    penta_fem_tetra_result_v1 tetra; /* Scalar P0 pressure at cell centroids. */
    uint64_t face_count,face_capacity;
    uint64_t* face_vertices; /* Three ascending one-based indices per face. */
    double* face_flux; /* Signed integrals, normal from the ascending index order. */
    double* flux_coefficients; /* Four per cell for J(x) = a + b*x. */
    double* cell_balance; /* Net outward flux minus the assembled source integral. */
} penta_fem_tetra_darcy_result_v1;

typedef struct penta_fem_tetra_darcy_api_v1 {
    uint32_t struct_size,abi_version;
    int (*solve)(const penta_fem_host_v1*,const penta_fem_tetra_request_v1*,
        penta_fem_tetra_darcy_result_v1*,char*,uint64_t);
} penta_fem_tetra_darcy_api_v1;

typedef const penta_fem_tetra_darcy_api_v1* (*penta_fem_tetra_darcy_query_function_v1)(uint32_t);
PENTA_NUMERIC_EXPORT const penta_fem_tetra_darcy_api_v1* penta_fem_tetra_darcy_query_v1(uint32_t);

#ifdef __cplusplus
}
#endif
#endif
