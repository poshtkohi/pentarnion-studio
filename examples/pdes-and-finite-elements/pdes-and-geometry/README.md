# Real and Pentarnion PDEs and geometry

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Solve a partial differential equation with `pdesolve`. |
| [`geometry.p`](geometry.p) | Scalar fields, implicit geometry and sampled real curve geometry. |
| [`paper_pde_eta0.p`](paper_pde_eta0.p) | Solve a partial differential equation with `pdesolve`. |
| [`paper_pde_eta1.p`](paper_pde_eta1.p) | Solve a partial differential equation with `pdesolve`. |
| [`paper_pde_compute.p`](paper_pde_compute.p) | Solve a partial differential equation with `pdesolve`. |
| [`paper_pde_compute_eta1.p`](paper_pde_compute_eta1.p) | Solve a partial differential equation with `pdesolve`. |

## Project notes

Current PDE scope: one-dimensional scalar componentwise diffusion with native real/Pentarnion local reactions; FD uniform grids, FE monotone grids. Periodic, constant Dirichlet and homogeneous Neumann boundaries. Classical explicit RK4 with checked conservative diffusion limits; reaction stiffness still requires smaller time\_step and refinement. P1 reaction load uses a nodal interpolant M\*F; FE RMS/mean use lumped nodal quadrature. General nonlinear weak forms, Robin/time- dependent boundaries, adaptive/stiff PDE integration,2D/unstructured FEM and PETSc/MFEM backends remain later extensions, not claimed by this example.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
