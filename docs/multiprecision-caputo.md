# Multiprecision Caputo trajectories

`mpfdesolve(model, initial, output_times, options(alpha="1/2",steps=128,digits=80))`
solves a common-order Caputo initial-value problem in real coordinates.
Use a checked symbolic model or a typed ODE definition that Studio can
lower to real coefficients. Typed Real, Pentarnion and declared immutable
algebra states use the existing coordinate lowering. For a complex model
write its real and imaginary equations as explicit real coordinates.

The `fdemodel` overload is
`mpfdesolve(descriptor,output_times,options(steps=128,digits=80))`.
Its order, lower terminal and initial data are part of the descriptor.
For ordinary model inputs, `t0` and `t1` default to the first and last
output times. Set them explicitly when output decimation omits either
endpoint. Grid spacing follows the interval and `steps`.
Off-grid values use piecewise linear interpolation in MPFR. The sampled
RHS is the fractional equation field. At the initial node it is the
field evaluated at the prescribed initial state. Extrapolation is rejected.

Studio forms the Caputo Volterra history convolution for
`0 < alpha < 1`. The initial field value may be nonzero, even when the
ordinary time derivative is singular at the lower terminal.
`method="pece"` takes a predictor, one correction and an accepted-state
RHS evaluation. `method="pi_trapezoid"` solves the implicit endpoint with
the symbolic real-coordinate Jacobian and damped MPFR Newton.
`atol`, `rtol`, `max_newton`, and `max_halvings` control the endpoint
solve. Only inadmissible mathematical trial states are candidates for
damping. Numeric failure preserves the accepted prefix and returns a
separate failure status and diagnostic. The normalized discrete residual
and correction check do not measure discretization error.

At exact `alpha=1`, Studio dispatches to its existing adaptive ordinary
MPFR solver. `unit_method` selects `"radau"`, `"radau7"` or `"midpoint"`.
`unit_max_steps` caps adaptive work. This path returns an explicit
ordinary operator and the actual integrator. An order that would round
to one at internal precision receives a diagnostic.

Use 2 to 1000 requested decimal digits. The MPFR calculation uses an
additional 56 binary guard bits. Precision of arithmetic and time-grid
accuracy are distinct. Plain numeric bindings preserve their
binary64-origin provenance. Use exact rational or decimal text for
order and scalar options when the textual value matters. Real precision
tensors and symbolic coefficient vectors can supply initial data and
times. Returned `t`, `values`, `rhs_values`, `refinement_maxima`
and `refinement_scaled_maxima` are MPFR symbolic arrays. Use `symnumeric(result.values)` explicitly
for display-only binary64 plotting. The `alpha` field retains its input
source and `alpha_point` retains the internal MPFR value.

Set `refinement=1` to compare complete N and 2N histories or `2` to add
4N. The result records the grids and each coordinate's maximum aligned
difference, both raw and scaled by max(1, the two state magnitudes). Start-up singularities can reduce the observed rate. The
direct methods store O(Nd) history and charge O(N²d) convolution work,
along with symbolic and nonlinear work. `max_work` is capped by the
host. Output size, internal storage and checkpoint size have separate
limits.

Use `retain_checkpoint=1`, then
`mpfderesume(model, result.checkpoint, options(additional_steps=64))`.
The versioned record holds the original initial state and lower
terminal, uniform grid step, full accepted state and RHS histories,
parameter bindings, model and algebra identity, and MPFR precision.
Use `analysisrecord`, `saveanalysis` and `loadanalysis` for a checkpoint
file. Resupply the matching model. The optional `parameters` entry must
match the original bindings. The step, precision and method are fixed on
resume. The supported fractional interval and MP backend apply to this
checkpoint path. A changed grid or precision requires reintegration.

The examples use analytic forcing from the gamma-function power rule
and a half-order relaxation value obtained independently from
`exp(t)*erfc(sqrt(t))`. The numerical acceptance tests
compare the affine forcing at 50 and 100 working digits and separately
check a half-order trajectory on nested grids. [Diethelm, Ford and Freed](https://ntrs.nasa.gov/citations/20020024453) and [Garrappa](https://www.mdpi.com/2227-7390/6/2/16).

[Program example](../examples/delay-and-fractional-equations/multiprecision-caputo/analytical-forcing-and-continuation.p) and [matching worksheet](../examples/delay-and-fractional-equations/multiprecision-caputo/analytical-forcing-and-continuation.pw).
