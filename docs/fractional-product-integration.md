# Numerical Caputo initial-value problems

Solve a finite-dimensional Caputo initial-value problem with one
common real order $0<\alpha\leq1$. Use dimensionless time and states,
or nondimensionalize the equations first. A checked native function
takes real time, the typed state and any fixed parameters. A typed
`ode` declaration can also supply the vector field. The solver
integrates in real coordinates and uses the native type and immutable
product table when evaluating the field. The output columns follow the
declared state order and the basis reported by `coordinate_layout`.

```text
native function real relaxation(real t,real y) {
    return -y;
}
record run=fdesolve(@relaxation,1,
    options(alpha=0.5,t0=0,t1=2,steps=512,method="pece"));
plot(run.t,run.values);
```

Give `alpha`, `t1` and the integer number of uniform `steps`. The
default `t0` is zero. An exact decimal or rational string retains
the specified order. If binary64 would round a nonunit order to one,
use the separate multiprecision route with sufficient digits.
At exactly one, `actual_method` reports `boost_odeint_rk4`.

- `method="pece"` uses a predictor and one correction, followed by
  evaluation of the accepted-state right-hand side.
- `method="pi_trapezoid"` solves the trapezoidal product-integration
  endpoint equation by damped Newton, using the native Jacobian.
  Set `atol`, `rtol`, `max_nonlinear` and `max_damping` for the
  nonlinear stopping and work controls. Check `status`, `completed`,
  `last_time`, `scaled_residual` and `scaled_correction`.

`rhs_values` holds samples of the field for the fractional equation.
The initial row is the sampled initial field. A nonzero initial
field is allowed even when the solution has a singular ordinary time
derivative there. These values do not supply ordinary dense output.

Use `output_stride` for retained integration nodes or `output_times`
for increasing times within the integration interval. Interpolation
between retained integration nodes is piecewise linear, as reported
by `interpolation`. Output sampling does not change the internal
memory. For `refine=1` or `refine=2`, whole solves are repeated
from the original initial state on successively doubled grids.
The refinement record reports maximum component discrepancies and
scaled discrepancies at common nodes. A supplied positive-definite
`metric` defines a Gram matrix in the current state coordinates.
`refinement_tolerance` is the comparison threshold for the reported
scaled discrepancy. The results carry numerical evidence.

Set `checkpoint=1` to retain a versioned record with complete accepted
states and field samples for the method. Keep the original problem,
order, step, method, coefficient basis and parameters when resuming.

```text
record first=fdesolve(@relaxation,1,
    options(alpha="1/2",t0=0,t1=1,steps=64,
            method="pi_trapezoid",checkpoint=1));
record checkpoint=first.checkpoint;
save("half-order.pws","checkpoint");
```

In a fresh Studio session, declare the matching callback or model and
run this command in the Command Window to restore the record.

```text
load("half-order.pws","checkpoint");
```

After the load completes, execute a second command so the checker can
see the restored record.

```text
record continuation=fderesume(@relaxation,checkpoint,
    options(additional_steps=64));
```

The continuation record starts at the previous accepted endpoint.
The convolution still uses the original lower terminal. Fixed
parameters can be bound with `parameters=options(...)` and are
validated against the checkpoint when provided again. To change the
grid or the precision, run from the original initial state. Direct
memory requires storage proportional to steps times state dimension
and work quadratic in the number of steps. The solver checks history
and native-work budgets and bounds the stored checkpoint separately
from requested output.

Use [Caputo descriptors](fractional-model-descriptors.md) for symbolic
equations and LaTeX. Run the paired [.p and .pw examples](../examples/delay-and-fractional-equations/fractional-relaxation)
for a scalar half-order reference and an implicit typed continuation.
See the [ordered algebra model](../examples/delay-and-fractional-equations/fractional-ordered-models)
and [manufactured five-coordinate solution](../examples/delay-and-fractional-equations/fractional-manufactured-pentarnion)
for algebra-valued fields. Compare the real-coordinate and complex
forms of a [half-order oscillator](../examples/delay-and-fractional-equations/fractional-complex-oscillator)
with component and phase plots, or verify the Gram-metric
transformation in [a nonorthogonal basis](../examples/delay-and-fractional-equations/fractional-basis-covariance).

For a differentiable coordinate `y` and $0<\alpha<1$, the Caputo
derivative is the integral of $y'(s)(t-s)^{-\alpha}/\Gamma(1-\alpha)$
from $t_0$ to $t$. The integrator uses the equivalent Volterra equation.
Initial data are the value $y(t_0)$. Retarded and neutral delays, mixed
orders, and fractional reset events have separate mathematical contracts.

The half-order relaxation overlay uses $e^t\operatorname{erfc}(\sqrt{t})$
as an independent analytic reference. See the
[original predictor–corrector report](https://ntrs.nasa.gov/citations/20020024453)
and the [numerical methods survey](https://doi.org/10.3390/math6020016).
