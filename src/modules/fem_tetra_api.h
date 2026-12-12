#ifndef PENTA_FEM_TETRA_API_H
#define PENTA_FEM_TETRA_API_H

#include "fem_volume_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PENTA_FEM_TETRA_ABI_V1 0x00010000u
enum {PENTA_FEM_TETRA_RESOURCE=7};

typedef struct penta_fem_tetra_request_v1 {
    uint32_t struct_size,all_dirichlet;
    penta_fem_volume_request_v1 base;
    uint64_t vertex_count,element_count,boundary_count,dirichlet_count,neumann_count;
    const double* vertices; /* xyz triples */
    const uint64_t *tetrahedra,*boundary_faces; /* one-based vertex IDs; last face column is its group */
    const uint64_t *dirichlet_groups,*neumann_groups;
    const double* neumann_flux;
} penta_fem_tetra_request_v1;

typedef struct penta_fem_tetra_result_v1 {
    uint32_t struct_size,reserved;
    penta_fem_volume_result_v1 base;
    uint64_t boundary_count,boundary_capacity;
    uint64_t *tetrahedra,*boundary_faces;
} penta_fem_tetra_result_v1;

typedef struct penta_fem_tetra_api_v1 {
    uint32_t struct_size,abi_version;
    int (*solve)(const penta_fem_host_v1*,const penta_fem_tetra_request_v1*,penta_fem_tetra_result_v1*,char*,uint64_t);
} penta_fem_tetra_api_v1;

typedef const penta_fem_tetra_api_v1* (*penta_fem_tetra_query_function_v1)(uint32_t);
PENTA_NUMERIC_EXPORT const penta_fem_tetra_api_v1* penta_fem_tetra_query_v1(uint32_t);

#ifdef __cplusplus
}
#endif
#endif
