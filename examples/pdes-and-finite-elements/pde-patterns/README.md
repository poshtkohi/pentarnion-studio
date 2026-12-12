# Two-dimensional real and Pentarnion PDE fields

Use `pdesolve2` on uniform rectangular grids to solve reaction–diffusion equations in real and Pentarnion fields. A separate heat-equation check compares the numerical field with an exact decay mode.

## Run in Studio

Open [project.pprj](project.pprj), open one of the scripts, and choose **Run File**.

| Script | Model and expected result |
| --- | --- |
| [Real reaction–diffusion](real_reaction_diffusion.p) | Evolve a logistic field with homogeneous Neumann boundaries and different diffusion coefficients along the two axes. |
| [Pentarnion coefficient fields](pentarnion_coefficient_fields.p) | Solve a periodic field and inspect its five retained coefficients. |
| [Heat-equation check](heat_equation_check.p) | Compare the final Dirichlet heat field with an exact sine mode. The script reports and checks that the maximum absolute error is below $0.002$. This script needs no figures. |

Use `pdeslice` to extract a spatial matrix from a stored time sample. Time indices start at one and Pentarnion coefficient indices run from zero to four. For a periodic axis, omit the repeated endpoint.

[Partial Differential Equations and Finite Elements examples](../README.md)
