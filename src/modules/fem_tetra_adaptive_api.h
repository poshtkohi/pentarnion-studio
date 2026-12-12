#ifndef PENTA_FEM_TETRA_ADAPTIVE_API_H
#define PENTA_FEM_TETRA_ADAPTIVE_API_H

#include "fem_tetra_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PENTA_FEM_TETRA_ADAPTIVE_ABI_V1 0x00010000u
enum {
    PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED=1,
    PENTA_FEM_ADAPTIVE_REFINEMENT_LIMIT,
    PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT,
    PENTA_FEM_ADAPTIVE_LINEAR_FAILURE
};

typedef struct penta_fem_tetra_adaptive_request_v1 {
    uint32_t struct_size,max_refinements;
    penta_fem_tetra_request_v1 tetra;
    uint64_t max_elements;
    double tolerance,mark_fraction;
} penta_fem_tetra_adaptive_request_v1;

typedef struct penta_fem_tetra_adaptive_level_v1 {
    uint64_t elements,dofs,marked_cells;
    uint32_t has_indicator,linear_converged;
    double indicator,reference_l2,relative_residual;
} penta_fem_tetra_adaptive_level_v1;

typedef struct penta_fem_tetra_adaptive_result_v1 {
    uint32_t struct_size,status;
    penta_fem_tetra_result_v1 tetra;
    uint64_t indicator_capacity,history_capacity,history_count;
    double* indicators;
    penta_fem_tetra_adaptive_level_v1* history;
} penta_fem_tetra_adaptive_result_v1;

typedef struct penta_fem_tetra_adaptive_api_v1 {
    uint32_t struct_size,abi_version;
    int (*solve)(const penta_fem_host_v1*,const penta_fem_tetra_adaptive_request_v1*,
                 penta_fem_tetra_adaptive_result_v1*,char*,uint64_t);
} penta_fem_tetra_adaptive_api_v1;

typedef const penta_fem_tetra_adaptive_api_v1* (*penta_fem_tetra_adaptive_query_function_v1)(uint32_t);
PENTA_NUMERIC_EXPORT const penta_fem_tetra_adaptive_api_v1* penta_fem_tetra_adaptive_query_v1(uint32_t);

#ifdef __cplusplus
}
#endif
#endif
