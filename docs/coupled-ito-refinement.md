# Coupled scalar Itô and Stratonovich refinement

`sdesolve_ito_refine(drift_coefficients,diffusion_coefficients,initial,options(...))`
simulates an autonomous real scalar stochastic differential equation.
The default `interpretation="ito"` uses `dX = a(X) dt + b(X) dW`.
Coefficients list ascending powers of the state in a scalar, row, or
column, up to total degree six. `method="milstein"` (the default) uses
the exact derivative of the supplied diffusion polynomial.
`method="euler"` uses Euler–Maruyama.

For `interpretation="stratonovich"`, the declared drift `a` multiplies
`dt` in the Stratonovich equation. Studio forms the equivalent Itô
drift `a + b b'/2` by exact rational polynomial arithmetic on the
input binary64 values, then rounds each coefficient once for the
numerical integrator. A degree-six diffusion can produce a degree-eleven
Itô drift. The returned `ito_drift_coefficients` records the effective
drift. The supplied coefficients and `interpretation` remain in the
result for replay. Geometric analytic references use the original
interpretation.

Supply positive `duration`, a `fine_steps` count divisible by four,
`paths` and an explicit nonnegative integer `seed`. The three grids
use `fine_steps/4`, `fine_steps/2` and `fine_steps`. All grids share a
Brownian path. Two consecutive finest increments give one middle increment
and four give one coarse increment. `terminal` has one row per path and
three columns from coarsest to finest. `brownian_terminal` gives the
terminal Wiener value.

The three `summary` rows contain sample mean and unbiased sample variance
where available. Each row of `paired` gives the RMS difference, signed
mean difference and standard error of the mean difference. The direction
is finer minus coarser. `sample_variance_available` indicates whether
sample variances and standard errors can be interpreted. `strong_order`
estimates the base-two log ratio of the successive paired RMS values when
both are nonzero. These are numerical diagnostics for the observed grids
and sample, with the identity observable for the weak differences.

For constant coefficients or geometric drift and diffusion, the report
includes the analytic mean and a terminal reference on the same Wiener
path. Check `reference_available`. Each row of `reference_errors` gives
RMS error, signed mean error and the paired standard error against that
reference. General nonlinear coefficients yield refinement differences
without an analytic reference. The methods are explicit. Nonlinear drift
and diffusion can require smaller steps or different integrators, and a
finite calculation provides no guarantee about existence or convergence.

Every path is keyed by the caller's seed and its one-based global path
number. Use `first_path` to independently replay a slice or extend an
ensemble with new paths. A saved result record contains the seed, first
path, path count, coefficient lists, initial value, grid, duration, method
and stream family. The thread budget reports `threads_used`; changes in
requested workers preserve samples and reduction order in the same
floating-point build. Separate calls with different finest grids draw
increments at different scales, so compare coupled grids within one call.
Approximate sample values may differ among floating-point platforms.

The kernel allows up to 250,000 finest steps, 100,000 paths and global
path numbers through one billion, subject to tighter runtime budgets.
This call covers fixed-grid integration of a scalar state with one Brownian driver.

[Program and worksheet](../examples/stochastic-equations/coupled-ito-refinement)
[Stratonovich conversion example](../examples/stochastic-equations/stratonovich-drift-conversion)

[Higham, An Algorithmic Introduction to Numerical Simulation of Stochastic Differential Equations](https://doi.org/10.1137/S0036144500378302)
