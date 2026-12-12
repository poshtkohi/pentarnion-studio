# Nonlinear neutral delay equations

Use `ddesolve_neutral_native(@rhs,lags,history,history_derivatives,options(...))`
for one to eight positive retarded lags. Supply a constant real lag or
vector of lags, a native lag function, or a tuple mixing native lag
functions and constants. In a mixed tuple, include both bound entries for
each constant lag and set them to that constant. An optional
`delay_parameters` tuple keeps the original positions. Use `options()`
as the entry for a constant.
Each lag callback takes real physical time and the present state before
its optional bound parameters. For callback lags, supply matching
`min_delay` and `max_delay` columns. Constant lags set their own bounds.

The RHS begins with real time and the present state. Supply one delayed
state argument for every lag, then one delayed derivative argument for
every lag in the same order. For two lags the signature starts with
`rhs(t, x, x_lag1, x_lag2, dx_lag1, dx_lag2)`. A delayed derivative is the
physical derivative evaluated at its retarded time. It is not the
time derivative of the composition `x(t-lag(t,x))`. Matching coordinate
widths, native types and algebra identities are checked.

Supply aligned finite history values and derivatives with uniform rows
from `t0 − max_delay` to `t0`. The solver checks right-hand derivative
compatibility against the final history derivative. The default relative
tolerance is `1e-10`, settable with `compatibility_tolerance`.
For a smooth native history function, use `@history` in the history
slot and `"automatic"` in the derivative slot. Studio evaluates the
compiled time derivative with all bound parameters fixed at each of
the `history_samples` uniform knots. Supply enough knots to resolve
the history. Initial derivative compatibility is still checked.

Specify `duration` and a maximum `step` no greater than the smallest lag
bound. The explicit numerical RK4 method of steps uses completed cubic
Hermite data for both delayed values and derivatives. On very short
panels where differencing stored states loses precision, it uses linear
interpolation of the recorded derivatives.

Set `neutral_gain_limit` in `[0,1)` to bound the maximum row sum of the
RHS Jacobian with respect to all delayed derivative coordinates at each
evaluated stage. The default is `0.95`. Native automatic differentiation
checks the gain at initial, trial and accepted stages. The returned
`sampled_neutral_gain` is the largest observed value. These sampled
checks do not prove a global Lipschitz bound or enclose the trajectory.
The same numerical bracketed and stationary event options as
`ddesolve_state` are available for potential delay breakpoints.

[Sampled-history program and worksheet](../examples/delay-and-fractional-equations/nonlinear-neutral-delays)
[Automatic-history program and worksheet](../examples/delay-and-fractional-equations/neutral-differentiated-history)