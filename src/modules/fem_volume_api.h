#ifndef PENTA_FEM_VOLUME_API_H
#define PENTA_FEM_VOLUME_API_H

#include "fem_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PENTA_FEM_VOLUME_ABI_V1 0x00010000u
typedef int (*penta_fem_volume_field_v1)(void*,double,double,double,double*,char*,uint64_t);

typedef struct penta_fem_volume_request_v1 {
    uint32_t struct_size,order,subdivisions[3],dirichlet_face_mask;
    double lower[3],upper[3];
    double diffusion,reaction,dirichlet_constant;
    /* Face order: x-min, x-max, y-min, y-max, z-min, z-max. */
    double neumann_flux[6];
    double relative_tolerance,absolute_tolerance,max_seconds;
    uint64_t max_iterations,max_work,max_bytes;
    penta_fem_volume_field_v1 forcing,dirichlet,exact;
    void *forcing_context,*dirichlet_context,*exact_context;
} penta_fem_volume_request_v1;

typedef struct penta_fem_volume_result_v1 {
    uint32_t struct_size,converged,has_exact,reserved;
    uint64_t dofs,vertices,elements,essential_dofs;
    uint64_t dof_capacity,vertex_capacity,element_capacity;
    double *dof_coordinates,*dof_values,*mesh_vertices;
    uint64_t* hexahedra; /* one-based MFEM vertex IDs */
    uint64_t iterations,field_evaluations,work_units,estimated_bytes;
    double residual_norm,relative_residual,l2_error,max_cell_width;
} penta_fem_volume_result_v1;

typedef struct penta_fem_volume_api_v1 {
    uint32_t struct_size,abi_version;
    int (*solve)(const penta_fem_host_v1*,const penta_fem_volume_request_v1*,penta_fem_volume_result_v1*,char*,uint64_t);
} penta_fem_volume_api_v1;

typedef const penta_fem_volume_api_v1* (*penta_fem_volume_query_function_v1)(uint32_t);
PENTA_NUMERIC_EXPORT const penta_fem_volume_api_v1* penta_fem_volume_query_v1(uint32_t);

#ifdef __cplusplus
}
#endif
#endif
