# Constant and clock-dependent mass matrices in multiprecision ODEs

Set `mass=M` in the options record of `mpodesolve` or
`mpcomplexodesolve` to integrate `M(t)y'=f(t,y)`. The model stores
the forcing `f` in the original state coordinates. Use a square symbolic
matrix in state order with entries that depend only on the declared clock.
For a constant mass, a rank-two precision tensor is also valid. A scalar
serves as a one-state mass matrix. The default mass is the identity.

The real route uses MPFR. The complex route uses the real coordinate
blocks `[Re(M),-Im(M); Im(M),Re(M)]` in interleaved order. Both the
midpoint and Radau methods factor a constant operator once. For
a clock-dependent mass, they factor the matrix at each distinct evaluation
time and use the same complete-pivot factors for the forcing and all
columns of the analytic state Jacobian. The returned tangent differentiates
the trajectory in the original state coordinates.

A precision tensor or typed scalar mass value contributes to inferred
working precision. Set `digits` explicitly to override that inference.
Use exact matrix source or precision entries to retain coefficients below
binary64 resolution. The integrator uses nearest-even rounding.

The solver rejects a matrix whose numerical rank is unresolved, whose
estimated roundoff amplification is too large, or whose inverse defect
against the original input at guard precision is too large. Inspect
`mass_matrix_kind` and `mass_real_coordinate_rank`. For an explicit mass,
`data` also includes a reciprocal infinity-norm condition estimate of
the real operator. For a clock-dependent mass, it is the smallest
estimate seen at checked evaluation times. These are point checks.
The supplied operator must stay nonsingular on the entire integration
interval. Step error estimates measure the reduced numerical ODE.
Singular or state-dependent mass equations require a separate method.

[Constant mass programs and worksheets](../examples/ordinary-differential-equations/multiprecision-mass-ode) ·
[Clock-dependent mass program and worksheet](../examples/precision-arithmetic/multiprecision-clock-mass-and-inverses)
