# Native High-Order Finite Elements

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`manufactured-quartic-solution.p`](manufactured-quartic-solution.p) | Solve a finite element model with `femsolve`. |
| [`mesh-refinement-convergence.p`](mesh-refinement-convergence.p) | Solve a finite element model with `femsolve`. |
| [`variable-coefficients-and-boundaries.p`](variable-coefficients-and-boundaries.p) | Solve a finite element model with `femsolve`. |
| [`local-adaptive-h1.p`](local-adaptive-h1.p) | — |
| [`mixed-p1-p3-coupled-fields.p`](mixed-p1-p3-coupled-fields.p) | Distinct H1 approximation spaces for two coupled physical scalar fields. |
| [`native-curved-surface.p`](native-curved-surface.p) | — |
| [`native-nonlinear-p4.p`](native-nonlinear-p4.p) | — |
| [`native-quasilinear-algebra-flux.p`](native-quasilinear-algebra-flux.p) | Ordered, state-dependent quaternion diffusion with compiler-generated AD. |
| [`pentarnion-nonlinear-h1.p`](pentarnion-nonlinear-h1.p) | — |
| [`transient-curved-surface.p`](transient-curved-surface.p) | — |
| [`transient-stiff-cubic.p`](transient-stiff-cubic.p) | Consistent-mass high-order FEM with compiler-generated nonlinear Jacobians. |

## Project notes

REAL HIGH-ORDER FINITE ELEMENTS (MFEM4.10) Open `project.pprj` and run a descriptive .p file explicitly.

- `manufactured-quartic-solution.p` — unstructured real square mesh, quartic exact solution, H1 P4 full nodal DOFs, sampled height plot, residual/L2 diagnostics and runtime-parameter cache reuse.
- `mesh-refinement-convergence.p` — real P1 mesh refinement and P2 order comparison.
- `variable-coefficients-and-boundaries.p` — native variable diffusion and nonzero Dirichlet data, reaction term, manufactured linear exact solution.

These are stationary real scalar elliptic PDEs, not time-dependent or Pentarnion-valued high-order FEM. The existing structured finite-difference/ P1 time-dependent and Pentarnion solvers remain separate APIs. MFEM calls are serial and serialized under Studio's shared CPU reservation. Every connected mesh component needs at least one selected Dirichlet edge. Unselected external tags have homogeneous natural Neumann conditions. No pure-Neumann mean constraint, adaptive mesh error estimator, distributed PETSc/MPI backend, or Linux execution is claimed by these examples.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
