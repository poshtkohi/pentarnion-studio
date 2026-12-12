# Nonlinear ODE boundary-value problems

`bvpsolve(model,initial,options(knots=K,left=L,right=R,target=b))`
solves a checked native ODE subject to `L*y(K(1))+R*y(K(end))=b`.
Each operator is an n-by-n real matrix, with one row per boundary
equation and one column per real ODE coordinate. Supply all fixed model
parameters through `parameters=options(...)`. Models can depend on time.

For selected multipoint conditions, use `node_constraints=C` in place
of both endpoint matrices. C has n rows and one block of n columns per
knot, in time order. The constraints apply to the concatenated states at
those knots. A model can represent an additional unknown constant by a
state with zero derivative and constrain that state through the same
matrix.

Start with `initial`, or supply `node_guess` with one state row at each
knot when shooting from different branch guesses. Multiple shooting uses
native CVODES BDF or Adams. It assembles each continuity Jacobian from
the analytic initial-state sensitivities and uses damped Newton steps.
The boundary equation and continuity residuals are then recomputed with
tighter IVP tolerances. The quoted residual tolerance is absolute.

`converged` means the Newton problem passed its numerical rank test and
both recomputed residuals met tolerance. `verified` refers to the
independent numerical residual test. The result retains samples,
the candidate node states, the iteration history and a reciprocal
condition estimate for the shooting Jacobian. A rank-deficient or
unresolved run retains its status and candidate data. These numerical
diagnostics do not certify existence or uniqueness of other branches.

The solver supports 2–13 increasing knots, 1–16 real coordinates and
at most 128 shooting unknowns. `samples_per_interval` controls output
sampling. `max_steps` is shared across all integrations, including
line-search and verification attempts.

[Multiple shooting example](../examples/ordinary-differential-equations/multiple-shooting-boundary-values)

## Adaptive collocation

Set `method="collocation"` for a piecewise cubic Hermite approximation.
The native kernel uses endpoint states and their ODE slopes to form the
cubic on each interval. It enforces the midpoint ODE equation in
Hermite–Simpson form, with an analytic state Jacobian and damped Newton
iteration. `tolerance` bounds the absolute collocation and boundary
residuals. Original knots stay in the mesh during refinement, so every
block of a provided `node_constraints` still multiplies its original
state coordinate.

The independent defect indicators sample the infinity norm of
`p'(t)-f(t,p(t))` at four interior, off-collocation Gauss–Legendre
points on each interval. Bisection marks intervals whose sampled defect
exceeds `defect_tolerance` (default 1e-5), in descending defect order if
the knot budget would be exceeded. Old node states are reused and the
previous cubic supplies the new midpoint guess. Supply `node_guess`
to choose distinct branch seeds. With only `initial`, all initial node
rows start from that state.

The final `knots` and `node_states` contain the refined mesh. `states`
samples the final cubic at the times in `t`.
`interval_defects` contains the per-interval indicators and
`defect_residual` their maximum. `mesh_history` columns report the knot
count, boundary residual, collocation residual and maximum sampled defect
for each mesh tried. `refinements` counts bisection rounds and
`rhs_evaluations` counts native callback evaluations.
`defect_checked=1` identifies a sampled defect check. The collocation
convergence status requires a full-rank discrete Jacobian and all three
residual tolerances. `mesh_limit` or `refinement_limit` retains the last
numerical candidate and indicates that the sampled defect remains too large.
Off-site samples do not bound the defect everywhere or certify error,
existence or uniqueness. This binary64 collocation interface takes
linear boundary conditions in the selected states. Use the
[MPFR shooting interface](multiprecision-boundary-values.md) for nonlinear
endpoint functionals and integral constraints.

The coordinate limit is 16. `max_knots` defaults to the smaller of 65
and the largest knot count with at most 128 Newton unknowns.
`max_refinements` defaults to 6, with a range of 0–16. `max_iterations`
applies to each mesh while `max_rhs_evaluations` (default 50000),
`max_seconds` and the session work budget apply to the whole run.
`rtol`, `atol` and `max_steps` are options for the shooting methods.
This collocation path uses binary64 throughout.

[Adaptive collocation program and worksheet](../examples/ordinary-differential-equations/adaptive-boundary-collocation)

## Phase-anchored forced periodic response

For a field with a known forcing period `T`, set the first and last
collocation knots to `t0` and `t0+T`. The absolute initial time `t0` fixes
the forcing phase. For a real scalar state, impose `left=-1,right=1,target=0`
to match the endpoint values. For a multi-coordinate system, use
the negative identity and identity for `left` and `right` and a zero
target column. The same numerical endpoint and sampled defect checks
apply to these conditions. The method uses the supplied forcing period.

The example sets `t0=1/4` and `T=1` for a forced first-order equation.
It checks both periodic endpoint matching and the solution's agreement
with the known sine response over the refined mesh.

[Program and worksheet](../examples/dynamics-and-bifurcations/forced-periodic-response)