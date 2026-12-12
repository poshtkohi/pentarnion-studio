# Variable and neutral delay equations

Both solvers run through the native delay-equation implementation and retain the checked script and worksheet language interface. Scalar precision follows the existing ordinary numeric runtime. All integration steps are explicit RK4. Reported work and breakpoints are diagnostics. These solvers do not supply a certified global error bound.

## Prescribed variable retarded delay

```text
ddesolve_variable(@rhs, history, options(delay_schedule=M, step=h, ...))
```

The callback is a checked native function with signature `(real t, current, delayed, parameters...)`. It returns the same numeric state type as the current and delayed states. As with `ddesolve`, the types are real, complex, Pentarnion, or an element of a declared algebra within the coordinate limit. In a real history matrix, each row contains all the coordinates of one sample. A Pentarnion history can also use one Pentarnion element per row. A native history callback may be supplied with `history_parameters` and `history_samples`. Its argument is physical time.

Supply a real 2-column matrix of `[elapsed time, lag]` with 2 to 1024 rows. The first elapsed time is zero. Elapsed times and delayed arguments `elapsed time - lag` must both strictly increase. Positive lags are linearly interpolated. The last elapsed time defines how long the integration runs. The optional `t0` shifts the physical time of the history, RHS calls, and outputs. The maximum step `h` must be positive and at most the minimum lag. The solver samples uniformly supplied history over `[t0 - initial lag, t0]` and interpolates it piecewise linearly.

The monotone delayed-time map locates the preimages of history knots and schedule knots. Steps end at these possible breakpoints, and accepted state values and derivatives support subsequent cubic Hermite history interpolation. The callback receives only already available delayed values. The output includes `minimum_delay`, `maximum_delay`, `potential_breakpoints`, `step_size` (the maximum step taken), `steps`, `rhs_evaluations`, `native_operations`, `t`, `values` and `derivatives`. The compatibility field `steps_per_delay` is zero for varying lags. Optional `max_steps` limits the actual aligned grid and defaults to 99,999. `max_native_operations` caps the native work. General state-dependent delays, multiple lags, vanishing delays and schedules whose delayed arguments are nonmonotone are outside this interface.

See [the time-varying delay program](../examples/delay-and-fractional-equations/variable-delay-feedback/variable-delay-feedback.p) and its [worksheet](../examples/delay-and-fractional-equations/variable-delay-feedback/variable-delay-feedback.pw).

## Constant linear neutral delay

```text
ddesolve_neutral(A, B, C, history, history_derivatives,
    options(delay=tau, steps=n, steps_per_delay=k, ...))
```

This solves `x'(t) = A*x(t) + B*x(t-tau) + C*x'(t-tau)` for real square coefficient matrices and up to 32 state coordinates. The single lag `tau` must be positive, and the infinity norm of `C` must be strictly below one. The history and history derivatives are matching real matrices with one row per uniform sample of `[t0 - tau, t0]`. Supply at least two rows. The number of steps per delay must be divisible by the number of history intervals. Omitting it uses the smallest multiple of the history interval count that is at least 64.

The solver requires the final supplied history derivative to agree with the right-hand equation at `t0`. For each coordinate the absolute discrepancy must be at most `compatibility_tolerance * max(1, abs(left slope), abs(right slope))`. The default tolerance is `1e-10`. The solver integrates the variable `z = x - C*x(t-tau)`, whose derivative uses delayed states rather than delayed derivatives. Cubic Hermite interpolation uses the supplied history slopes. It then reconstructs the physical state and its derivative at each accepted step. The returned `neutral_norm` and `initial_derivative_jump` report the coefficient norm and the measured compatibility residual. The result also includes the time grid, physical states and derivatives, step count, potential breakpoints, and native work. Nonlinear neutral equations and neutral equations with multiple or variable lags are outside this interface.

See [the neutral delay program](../examples/delay-and-fractional-equations/neutral-delay-history/neutral-delay-history.p) and its [worksheet](../examples/delay-and-fractional-equations/neutral-delay-history/neutral-delay-history.pw).
