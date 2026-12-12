# Conservative symbolic diffusion and sparse Krylov reduction

`pde_discretize(x,faces,options(...))` lowers a one-dimensional diffusion
equation of the form `storage(x) * u_t = (diffusion(x) * u_x)_x -
reaction(x) * u + source(x)` to a cell-centered finite-volume descriptor.
Declare one real symbolic coordinate `x`. Give strictly increasing cell faces
in a real vector. The four coefficients are exact univariate polynomials up
to degree 32. Specify `diffusion`. Storage defaults to 1 and reaction and
source default to 0.

Use `left` and `right` to choose the homogeneous boundary conditions
`"neumann"` (default), `"dirichlet"`, or `"robin"`. Each Robin end needs
its corresponding nonnegative `left_leakage` or `right_leakage`. The
coefficient multiplies the boundary trace in the outward flux law. A
half-cell diffusive resistance and the Robin resistance act in series.
Neumann contributes zero flux. Dirichlet applies a zero end value.

The exact polynomial kernel checks and expands the coefficients, then
converts them to finite numerical coefficients. The finite-volume
operator samples storage, reaction and source at centers and diffusion
at faces. It checks sampled storage and diffusion are positive and
sampled reaction is nonnegative. These checks apply to the discrete
operator and do not establish continuous positivity between samples.
The grid may be nonuniform. Each edge contributes one equal and
opposite pair of fluxes.

The descriptor represents `M u' = -K u + f` with one diagonal mass per
cell and a symmetric tridiagonal stiffness. `grounding` contains the
lumped reaction and boundary terms. Each adjacent pair contributes
`conductance(i)*(u(i+1)-u(i))^2` to the energy form. The diagonal
`mass` and pairwise flux form allow the workflow to store the full
model without dense state matrices. The `load` column is the
cell-integrated midpoint approximation of the source. The size limit
is 32,768 cells, subject to the numerical output and work budgets.

## Sparse collocated reduction

Use `pde_krylov_reduce(model,ports,rank[,options(...)])`. The `ports`
matrix has one row per cell and up to eight forcing directions. For
example, use `model.load` as a single direction with a time-varying
amplitude. The matching measurement is the transpose of the discrete
forcing operator. `shift` is a strictly positive real value, with a
default of 1. Seed vectors come from sparse solves with `K + shift*M`.
The algorithm expands them with repeated applications of
`(K + shift*M)^(-1) M` and mass-weighted reorthogonalization.
The actual returned rank can be smaller than the requested rank when
a direction deflates. The requested rank is at most 32.

The reduced `mass` and `stiffness` are congruence projections under
one common `lift`. The reduced `input` and `C` describe collocated
forcing and observation. `A` and `B` additionally provide standard
ODE coordinates. `project` is a mass-weighted left inverse of the
lift. Congruence preserves discrete nonnegative dissipation and the
same forcing/measurement power pairing. Set `preserve_mean=1` to
retain the constant mode of a descriptor with zero grounding.
`storage_output` reconstructs the weighted total storage from the
reduced state. The solver reports a numerical projection check and
shifted sparse solve backward residual.

The reduced model uses binary64 coefficients and numerical
factorization. It represents a selected trial subspace of the
discrete system. The diagnostics do not enclose the continuous PDE
discretization or general time-dependent reduction error.

[Program and worksheet](../examples/pdes-and-finite-elements/sparse-symbolic-diffusion) ·
[Finite-volume diffusion methods](https://math.univ-cotedazur.fr/u/minjeaud/Donnees/JourneesNumeriques_14-1/TP/Nice2014.pdf) ·
[Passive congruence projection](https://www2.ee.washington.edu/research/ssrl/workspace/mor/public/biblio/prima.pdf)
