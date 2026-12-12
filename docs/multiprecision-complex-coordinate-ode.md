# Complex multiprecision ODE integration

`mpcomplexodesolve(symbolic_model,initial,sample_times[,options(...)])`
integrates one to eight complex states with a real clock. Create the
model with `symode(rhs, states, time)`. Initial coordinates may be
`mpcomplex` scalars or rank-one precision tensors. Clock times and
tolerances must be real. Select `method="midpoint"` for the nonstiff
MPFR integrator, `method="radau"` for fifth-order Radau IIA, or
`method="radau7"` for [seventh-order Radau IIA](multiprecision-seventh-order-radau.md).

The lowered equation writes the real and imaginary parts of each
complex coordinate separately. The supported expressions are
polynomials, rational expressions with retained pole guards,
`exp`, `sin`, `cos`, `sinh`, `cosh`, `conj`, `realpart` and
`imagpart`. The functions `tan`, `cot`, `sec`, `csc`, `tanh`, `coth`,
`sech` and `csch` are evaluated as guarded complex quotients. The principal
complex `log`, `log10` and `sqrt` are also supported on the open plane cut
along the nonpositive real axis. The lowering uses the real log modulus
and the principal phase. The square root uses the exponential of half the
principal logarithm. Principal `asin`, `acos`, `atan`, `asinh`, `acosh`,
and `atanh` use analytic real-coordinate formulas and retain their cuts.
The solver also accepts `abs` and `arg`. It requires a differentiable
modulus for stiff or tangent integration and restricts argument to the
open principal domain.
[NIST principal branch definitions](https://dlmf.nist.gov/4.2)

Domain checks enforce (y^2+(x+|x|)^2>0) for each evaluated complex
argument (x+iy). The solver differentiates the real-coordinate
formula for the analytic Jacobian and tangent. Check the real
provenance guards when investigating a failed stage. Branch feasibility
is checked at numerical evaluations. Continuous coverage between
those evaluations requires separate validation. Higher precision may
be needed to resolve points very close to the cut and when sums in the
inverse formulas lose significant digits. Constants and parameters
remain at the chosen working precision.

[Principal-log and square-root example](../examples/precision-arithmetic/multiprecision-complex-branches)

[Guarded complex stiff program and worksheet](../examples/ordinary-differential-equations/multiprecision-complex-meromorphic-radau)

The report returns packed complex state values and real sample times.
The `values_tensor` uses `mpcomplex` cells when tensor outputs are
enabled. With `tangent=1`, the tangent and finite-time growth rates
refer to the interleaved real chart
`[Re z1, Im z1, Re z2, Im z2, ...]`. Consequently the tangent has
twice as many coordinates as the packed state. This derivative
convention applies to nonholomorphic expressions such as `conj`.

The example solves `z′ = conj(z)` and checks that the two real
coordinates grow and decay with opposite exponential rates. It
also checks the corresponding real tangent.
[Complex MP example](../examples/ordinary-differential-equations/multiprecision-complex-coordinate-ode)
