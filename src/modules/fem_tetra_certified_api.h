#ifndef PENTA_FEM_TETRA_CERTIFIED_API_H
#define PENTA_FEM_TETRA_CERTIFIED_API_H
#include "fem_tetra_adaptive_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1 0x00010000u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_LIFT 0x00010001u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_MIXED 0x00010002u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_AFFINE_DIFFUSION 0x00010003u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_NEUMANN_GAUGE 0x00010004u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_PHYSICAL_FLUX 0x00010005u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_QUADRATIC_DIFFUSION 0x00010006u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_AFFINE_REACTION 0x00010007u
#define PENTA_FEM_TETRA_CERTIFIED_ABI_V1_ROBIN 0x00010008u

typedef struct penta_fem_tetra_certified_request_v1 {
    uint32_t struct_size;
    penta_fem_tetra_adaptive_request_v1 refinement;
    uint64_t flux_rows;
    const double* flux; /* [x degree, y degree, z degree, flux_x, flux_y, flux_z] rows */
    /* Optional extension after the original v1 prefix. Read only if struct_size includes these fields. */
    uint64_t state_rows;
    const double* state; /* [x degree, y degree, z degree, q] rows for positive reaction */
    /* Available when the query accepts PENTA_FEM_TETRA_CERTIFIED_ABI_V1_LIFT. */
    uint64_t lift_rows;
    const double* lift; /* [x degree, y degree, z degree, g] rows for the Dirichlet lift */
    uint64_t correction_capacity;
    double* correction_dofs; /* Receives the exact-as-binary64 homogeneous P2 DOFs. */
    /* Optional 4-by-6 row-major table for the AFFINE_DIFFUSION ABI.
       Rows multiply 1, x, y, z. Columns are xx, yy, zz, xy, xz, yz. */
    const double* diffusion_affine;
    /* Opt-in pure Neumann Poisson contract. Set to one for a vertex pin per component. */
    uint32_t neumann_gauge;
    /* Independent exact load rows [x degree, y degree, z degree, coefficient]. */
    uint64_t forcing_polynomial_rows;
    const double* forcing_polynomial;
    /* Interpret flux rows as physical flux J, rather than a gradient witness. */
    uint32_t physical_flux;
    /* Optional row-major 10-by-6 tensor for 1, x, y, z, x^2, y^2, z^2, xy, xz, yz. */
    const double* diffusion_quadratic;
    /* Optional c(x,y,z) = c0 + c1*x + c2*y + c3*z, strictly positive. */
    const double* reaction_affine;
    uint32_t rt0_flux;
    uint64_t rt0_capacity;
    double* rt0_coefficients; /* [a_x,a_y,a_z,b] per cell for the physical flux a + b*x. */
    uint64_t robin_rows;
    const double* robin; /* [boundary group, positive coefficient, constant load] rows. */
} penta_fem_tetra_certified_request_v1;

typedef struct penta_fem_tetra_certified_api_v1 {
    uint32_t struct_size,abi_version;
    int (*solve)(const penta_fem_host_v1*,const penta_fem_tetra_certified_request_v1*,
                 penta_fem_tetra_adaptive_result_v1*,char*,uint64_t);
} penta_fem_tetra_certified_api_v1;

typedef const penta_fem_tetra_certified_api_v1* (*penta_fem_tetra_certified_query_function_v1)(uint32_t);
PENTA_NUMERIC_EXPORT const penta_fem_tetra_certified_api_v1* penta_fem_tetra_certified_query_v1(uint32_t);
#ifdef __cplusplus
}
#endif
#endif
