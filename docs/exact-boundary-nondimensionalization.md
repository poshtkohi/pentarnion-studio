# Exact nondimensionalization of boundary conditions

The `nondimensional_ode` operation accepts exact polynomial residuals to
set equal to zero at the two endpoints. Use `boundary_left` and
`boundary_right` for independent coordinate columns, ordered like the
original state column. Use `boundary_residuals` for the physical residual
column. Every endpoint-variable name must be distinct.

If a residual uses physical time explicitly, declare its two independent
symbols in `boundary_clock=[t_initial;t_final]`. Both time symbols use
the same positive characteristic time scale as the ODE. Optional
`boundary_times` gives two increasing exact physical time values. The
operation divides them by the time scale to obtain the scaled endpoints.

The returned `boundary_residuals` column uses the same names for scaled
coordinates. It substitutes the physical state scales separately at both
endpoints. The boundary equations keep their original zero sets under
the invertible map. The kernel independently applies the inverse to
each residual and endpoint time, and reports
`boundary_evidence="exact_endpoint_inverse_checked"`.

Bounded coverage includes at most eight independent variables across
both endpoints and the optional clock, and 16 exact unguarded polynomial
residuals. The operation scales supplied equations. It neither solves
the boundary-value problem nor proves compatibility of its conditions.

[Program and worksheet](../examples/geometry-and-physical-models/exact-boundary-nondimensionalization)
