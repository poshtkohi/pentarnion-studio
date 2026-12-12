# Partial Differential Equations and Finite Elements

Explore diffusion and conservation laws on structured grids, or solve elliptic and surface problems on meshes. The examples include real, quaternion, Clifford and Pentarnion fields.

## Start here

| Example | What to try |
| --- | --- |
| [Heat equation on a grid](pde-patterns/) | Run `heat_equation_check.p` and compare a two-dimensional diffusion solve with an exact heat mode. The same project includes real and Pentarnion reaction–diffusion scripts. |
| [Clifford Maxwell–Kerr wave](1D-clifford-wave-pde/) | Compare linear and nonlinear wave profiles with characteristic reference solutions and examine how the error changes under mesh refinement. |
| [Implicit time integration](implicit-pdes/) | Start with `adaptive-stiff-reaction.p` to inspect accepted and rejected steps for a stiff nonlinear reaction. |
| [Pure-Neumann finite elements](elliptic-fem/) | Use a prescribed mean and zero normal flux, then check the finite-element solution against a manufactured cosine profile. |
| [Diffusion on a surface](surface-diffusion/) | Diffuse a heat mode on a sphere or add a Pentarnion reaction on a triangulated surface. |
| [Three-dimensional Poisson convergence](three-dimensional-poisson-convergence/) | Solve a manufactured problem on a cube and compare refinements of linear and quadratic tetrahedral elements. |

Open the example's `.pprj` file in Studio and choose **Run File**. Keep the accompanying files together when copying a project, especially for examples that load plot styles or write figures and movies.

[All example categories](../README.md)
