# Multiprecision ODE parameter sensitivity

Pass `sensitivity=[a;b]` to `mpodesolve` or `mpcomplexodesolve`
and bind each selected symbol in `parameters=options(a=...,b=...)`.
The order in the sensitivity vector determines the parameter columns.
Each derivative holds the initial state, the sample clock and the
other parameter values fixed. A supplied mass matrix is held fixed with
respect to each selected parameter. Its entries may depend on the clock.

The backend augments each selected parameter by a constant coordinate
with derivative zero. Differentiating the augmented field yields the
variational equations for the initial-state and parameter blocks.
The existing MPFR tangent integrator advances the full system and a
mass solve is applied to the matching augmented equations.
Both midpoint extrapolation and Radau are available. When using
`mpcomplexodesolve`, a parameter direction varies the real part of the
binding with its imaginary part fixed. Each complex output state gives
real and imaginary sensitivity rows, in interleaved order. This also
applies when the symbolic RHS includes conjugation.

The combined state and selected parameter coordinates must fit within
sixteen real coordinates. Complex states and promoted parameters occupy
two coordinates each. The usual lossless output and work limits apply.
`tangent=1` also returns the physical initial-state tangent and its
finite-time QR rates. The ordinary trajectory always excludes the
extra constant coordinates. When a mass matrix is supplied, the solver
scales the added zero-rate mass rows by the largest modulus of a constant
physical block or by the Frobenius norm of a clock-dependent physical block.
The condition estimate in `data` then describes the scaled augmented matrix.

`sensitivity` has one row per time and flattened columns in state
coordinate order with the parameter index varying fastest.
`sensitivity_count` is the number of selected parameters and
`sensitivity_parameters` lists their names in JSON text. For tensor
reports with output enabled, `sensitivity_tensor` has axes
`[time,real_state_coordinate,parameter]` and stores MPFR real points.
The sensitivities are numerical derivatives with local error control.

[Real constant mass program and worksheet](../examples/ordinary-differential-equations/precision-ode-parameter-sensitivity) ·
[Complex conjugation program and worksheet](../examples/ordinary-differential-equations/complex-ode-parameter-sensitivity)
