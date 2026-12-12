 {"PENTA-ode","Ordinary Differential Equations","ODE guide · Native initial-value problems",QStringLiteral(R"HELP(
Integrate an initial-value problem with `ode` and `odesolve`. Studio solves the ordered equations you declare and returns a `solution` containing time and the named states. Use `deval` to evaluate between the returned times, or `odeevents` to inspect threshold crossings.

## Choose A Workflow

| I Want To | Start Here |
| --- | --- |
| Write and solve my first model | [Solve A First Initial-Value Problem](penta-help://topic/PENTA-ode-first-solve) |
| Decide whether to use BDF, Adams, ERK or ESDIRK | [Choose A Method and Tolerances](penta-help://topic/PENTA-ode-methods) |
| Stop at a threshold or record a crossing | [Detect Events and Stop At A Threshold](penta-help://topic/PENTA-ode-events) |
| Evaluate between samples, plot states or measure solver work | [Inspect, Interpolate and Plot A Solution](penta-help://topic/PENTA-ode-output) |
| Pass Pentarnion parameters, compare brackets or compute sensitivities | [Algebra-Valued Models and Sensitivities](penta-help://topic/PENTA-ode-models) |

## Run An Example In Studio

1. From Home, choose Open Project and open the `project.pprj` inside examples/ordinary-differential-equations/ode-decay.
2. Open `main.p` in the Project pane and choose Run File (F5).
3. Read the Command Window. The example starts with all five basis coefficients equal to 1 and multiplies them by the same exponential decay. It returns 11 samples of a five-coordinate state over `t = 0` through `t = 1`.
4. Change the value passed to `rate` and run the file again. Increasing a positive rate makes every coefficient decay faster. The same checked model is reused.

The first run of a saved script or worksheet may take longer while Studio compiles the checked model and its callbacks. A changed initial value, rate, method or tolerance reuses the compatible native code. The `ODE_GUIDE.txt` and specs/ode_v0_2.txt describe the original native solver contract. Advanced options are documented in specs/research_v0_2.txt.

For an equation that also depends on space, start with [Partial Differential Equations](penta-help://topic/PENTA-pde). For symbolic coordinate equations and exact derivatives, see [Symbolic Computing](penta-help://topic/PENTA-symbolic).
)HELP")},
 {"PENTA-ode-first-solve","Solve A First Initial-Value Problem","Ordinary differential equations · Worked example",QStringLiteral(R"HELP(
Solve a scalar decay problem and check it against a known solution. The model is \(y'=-a y\), with \(y(0)=2\) and \(a=0.5\). Its exact value at \(t=2\) is \(2 e^{-1}\), about 0.735759.

## Run The Example

Create a new .p script, paste this block and choose Run File (F5). In a .pw worksheet, paste it into a code group and choose Run Group.

```p
% y is the evolving state. rate is fixed during a solve.
ode decay(t, real y; real rate) {
    y' = -rate*y;
}

% y=2.0 is the initial condition at t0, not an assignment in the model.
solution s = odesolve(decay, y=2.0, rate=0.5,
    t0=0.0, t1=2.0, sample_step=0.25,
    method="bdf", rtol=1e-9, atol=1e-11);

real end_value = s.y(end);
display("Final y", end_value);
assert(abs(end_value - 2.0*exp(-1.0)) < 1e-7);
```

## Read The Code and Output

- `t` is the real-valued ODE clock. The name before the semicolon is the state `y`, and the `real rate` parameter after it is supplied by the call. To declare two coupled states, write both before the semicolon and give each its own primed equation.
- `odesolve` takes an earlier model followed by named arguments. Pass the initial value of every state and the value of every parameter. Changing the parameter at this call changes the experiment while preserving the model definition.
- `s.t` holds the nine requested sample times from 0 to 2. `s.y` holds the matching state values. `s.y(end)` selects the last sample. The `assert` compares it with the known exact value and should complete silently.
- Change the initial value to 4.0 and update the expected expression. The final value doubles. Use this simple change to check that you edited the initial value of the model you ran.

## Fix Common Declaration Errors

- A name from the surrounding script is not captured implicitly. Add it as a typed model parameter and pass it to `odesolve`.
- Keep plotting, file access and setup in the script or worksheet outside the `ode` block. Within the declaration, write the supported equations as derivatives, one per state.
- Use the exact case and spelling of state and parameter names. Keep `t0`, `t1` and solver option names free for the call.

Next, [Choose A Method and Tolerances](penta-help://topic/PENTA-ode-methods) or [Inspect, Interpolate and Plot A Solution](penta-help://topic/PENTA-ode-output). The shipped example in examples/ordinary-differential-equations/ode-decay uses the same decay model with a Pentarnion state.
)HELP")},
 {"PENTA-ode-methods","Choose A Method and Tolerances","Ordinary differential equations · Solver options",QStringLiteral(R"HELP(
All four `odesolve` methods take adaptive internal steps. Choose the method for the equation and choose the output time grid for the data you need to plot or save.

| Set `method` To | Start Here When | What Studio Uses |
| --- | --- | --- |
| `"bdf"` | The model is stiff, or stiffness is unknown | Implicit, variable-order backward differentiation, orders 1–5. This is the default. |
| `"adams"` | The model is smooth and nonstiff | Variable-order Adams–Moulton, orders 1–12. |
| `"erk"` | The model is nonstiff and an explicit method is useful | Dormand–Prince 5(4), with an embedded error estimate. |
| `"esdirk"` | The model is stiff and you want an implicit Runge–Kutta comparison | ESDIRK 4(3), with an embedded error estimate. |

## Control Error and Output

- `rtol` controls the relative part of the local error test (default `1e-7`). `atol` controls its absolute part (default `1e-9`). Near zero the absolute tolerance governs. One scalar absolute tolerance applies to each real coordinate. Rescale variables when very different coordinate magnitudes make that single scale impractical.
- `sample_step` sets the spacing of the returned time series. A smaller value gives more plotted points and increases retained data. Use `max_step` if you need to limit the integrator's step size, for example near a short-lived feature. Use `output_times` for a custom ordered list.
- The default `jacobian="analytic"` differentiates the checked real-coordinate model. `jacobian="finite_difference"` offers a comparison for BDF, Adams and ESDIRK. ERK evaluates no Jacobian. Studio keeps the method you select for the whole solve.
- Check accuracy by tightening tolerances and comparing at the same physical times. The tolerance controls local error, while the comparison shows how sensitive your reported solution is to the settings.

## Compare Two Methods

This system has a fast state \(v=e^{-1000t}\) and a slow state \(x=e^{-t}\). Compare the numerical work for reaching \(t=1\), where \(v\) should be near zero and \(x\) should be close to 0.367879.

```p
ode two_rates(t, real x, real v) {
    x' = -x;
    v' = -1000.0*v;
}
solution implicit_run = odesolve(two_rates, x=1.0, v=1.0,
    t0=0.0, t1=1.0, sample_step=0.1, method="bdf");
solution explicit_run = odesolve(two_rates, x=1.0, v=1.0,
    t0=0.0, t1=1.0, sample_step=0.1, method="erk");
record implicit_stats = odestats(implicit_run);
record explicit_stats = odestats(explicit_run);
display("Internal steps, BDF and ERK", implicit_stats.steps, explicit_stats.steps);
assert(abs(implicit_run.x(end) - exp(-1.0)) < 1e-6);
assert(abs(explicit_run.x(end) - exp(-1.0)) < 1e-6);
assert(abs(implicit_run.v(end)) < 1e-6 && abs(explicit_run.v(end)) < 1e-6);
```

Both solutions have the same output times. This fast-decay example typically needs more ERK steps because the fast mode constrains explicit stability. Treat the counts as diagnostics, since method and problem changes affect them.

## If The Solver Takes Too Long

- An explicit method can take many tiny steps on a stiff problem. Try BDF, compare the state history, and inspect `steps`, `rhs_evaluations` and `error_test_failures` from `odestats`.
- For a failure near a singularity or a domain restriction, inspect the model and initial values. Shorten the interval to locate the failure before increasing work limits such as `max_steps` or `max_seconds`.
- If only the returned sample budget was exceeded, increase `sample_step` or request fewer `output_times`. This keeps the same accuracy settings.

See examples/ordinary-differential-equations/ode-methods and [Inspect, Interpolate and Plot A Solution](penta-help://topic/PENTA-ode-output).
)HELP")},
 {"PENTA-ode-events","Detect Events and Stop At A Threshold","Ordinary differential equations · Zero crossings",QStringLiteral(R"HELP(
Use a native event function to locate a crossing \(g(t,y)=0\). For decay from 1 with rate 0.7, the crossing of \(y=0.5\) occurs at \(\log(2)/0.7\), approximately 0.990210.

## Stop The Solve At The Crossing

```p
ode decay(t, real y; real rate) {
    y' = -rate*y;
}

% Arguments match the time, state and parameter order of the ODE.
native function real half_height(real time, real y, real rate) {
    return y - 0.5;
}
solution stopped = odesolve(decay, y=1.0, rate=0.7,
    t0=0.0, t1=4.0, sample_step=0.4, method="bdf",
    rtol=1e-10, atol=1e-12, events=half_height,
    event_direction=-1, event_terminal=1);
record hits = odeevents(stopped);
display("Crossing time", hits.t(1));
assert(abs(hits.t(1) - log(2.0)/0.7) < 1e-7);
assert(abs(stopped.y(end) - 0.5) < 1e-7);
```

## Read The Event Record

- `event_direction=-1` detects crossings from positive to negative in increasing physical time. Use `1` for negative to positive or `0` for either direction. The sign has the same physical meaning during backward integration.
- `event_terminal=1` stops at the localized crossing and returns the crossing as the last solution sample. `event_terminal=0` continues integration and records crossings separately. The crossing can lie between requested output times.
- `odeevents(s)` provides `t` (event times), `y` (one row of real state coordinates per event), `index` (event component), `direction` and `terminal`. Test whether times were returned before indexing when the model may have no crossing.
- Event callbacks can return a tuple for several conditions. Use matching direction and terminal vectors if the conditions need different rules.

## If You Expected A Crossing

Check the sign of the event function before and after the expected time, the event direction, and the actual integration interval. Root detection is intended for continuous events that cross zero. A tangential contact can be missed. For rapidly repeated crossings, inspect the event function at closer times and test a smaller `max_step`.

An ordinary event can record a time or terminate the solve. For a state jump, such as an impact changing velocity, use a hybrid solver with an explicit reset. See examples/ordinary-differential-equations/advanced-odes and examples/differential-algebraic-equations/hybrid-event-sensitivities.
)HELP")},
 {"PENTA-ode-output","Inspect, Interpolate and Plot A Solution","Ordinary differential equations · Results and diagnostics",QStringLiteral(R"HELP(
An ODE `solution` exposes `s.t` and one member for each declared state. A real model exposes a real-valued state history. A Pentarnion state preserves all five coefficients. Use `coeff(s.p,0)` for the scalar component and indices 1, 2, 3 and 4 for \(i,j,k,\ell\).

## Read Samples and Evaluate Between Them

These two states decay at different rates. The solver stores output at 0, 0.5, 1.0, 1.5 and 2.0. The query at 0.35 uses `deval`, and the third argument selects a state because the solution has two.

```p
ode two_components(t, real x, real y) {
    x' = -x;
    y' = -2.0*y;
}
solution s = odesolve(two_components, x=1.0, y=1.0,
    t0=0.0, t1=2.0, sample_step=0.5, dense_output=1,
    rtol=1e-9, atol=1e-11);
real x_at_query = deval(s, 0.35, "x");
display("Interpolated x at t = 0.35", x_at_query);
assert(abs(x_at_query - exp(-0.35)) < 1e-7);

vector view_times = linspace(0.0, 2.0, 81);
vector view_y = deval(s, view_times, "y");
figure(1, "Name", "Decay between stored samples");
plot(view_times, view_y);
xlabel("Time"); ylabel("y");
```

The queried value is about 0.704688. The figure shows the second state falling smoothly from 1 to \(e^{-4}\). To plot stored output directly, use `plot(s.t,s.y)`. `deval` evaluates retained integrator interpolants when available. With dense output disabled or absent, interpolation can use endpoint-slope information when retained. Keep all query times inside the available solution interval.

## Useful Result Queries

| Query | Use It For |
| --- | --- |
| `display(s)` | A compact run summary with state-coordinate and output counts. |
| `odestats(s)` | Internal steps, RHS and Jacobian evaluations, error-test failures, elapsed solve time, and cache reuse. |
| `odewindow(s,start[,stop])` | Select already stored samples from an absolute time interval, for example after a transient. The first stored sample can follow the requested boundary. |
| `odeevents(s)` | Enumerate event times and crossing states. |
| `odesens(s[,direction])` | Retrieve fixed-time sensitivities if requested in the solve. |

For a Pentarnion trajectory projected onto three basis directions, use `plot3("i","j","k",s.p)`. Change those basis labels to inspect different projections of the same underlying trajectory. For backward integration, set `t1<t0` and keep `sample_step` positive.

See examples/ordinary-differential-equations/advanced-odes and [Detect Events and Stop At A Threshold](penta-help://topic/PENTA-ode-events).
)HELP")},
 {"PENTA-ode-models","Algebra-Valued Models and Sensitivities","Ordinary differential equations · Ordered algebra and derivatives",QStringLiteral(R"HELP(
Declare an algebra-valued state directly in the equation. A Pentarnion state supplies five real coordinates to the solver in the ordered basis \((1,i,j,k,\ell)\). Keep the parentheses of an ordered product exactly as specified by your model.

## Compare Two Bracketings

Here both solves use identical \(A\), \(B\) and \(p(0)\). Only \(\eta\) changes. The first call selects \(A p+B(pp)\), and the second selects \(A p+(Bp)p\). The example shows how to vary a model parameter without redefining the native equation.

```p
use_algebra("A_gamma", gamma=1);
ode brackets(t, pentarnion p; pentarnion A, pentarnion B, real eta) {
    p' = A*p + (1.0-eta)*(B*(p*p)) + eta*((B*p)*p);
}
pentarnion a = -0.5-2*i+0.5*j-k-0.5*ell;
pentarnion b = 1+2*j-0.5*ell;
pentarnion initial = (1-i-j+k-ell)/2.0;
solution right_group = odesolve(brackets, p=initial, A=a, B=b, eta=0.0,
    t0=0.0, t1=1.0, sample_step=0.1);
solution left_group = odesolve(brackets, p=initial, A=a, B=b, eta=1.0,
    t0=0.0, t1=1.0, sample_step=0.1);
real endpoint_distance = norm2(right_group.p(end)-left_group.p(end));
display("Squared distance between endpoints", endpoint_distance);
assert(endpoint_distance > 1e-6);
```

The squared distance compares all five coordinates at the same ending time. This short calculation demonstrates different trajectories for the two bracketings. The longer published-study project in examples/published-studies/paper1-bracketing shows component histories and projections.

## Differentiate A Trajectory

Use `sensitivities="parameters"`, `"initial"` or `"all"` with `method="bdf"` or `"adams"`. `odesens(s,1)` obtains the first direction. With `"all"`, parameter directions precede initial-state directions. A direction with an algebra-valued state produces one column per real state coordinate and one row per output sample.

For \(y(t)=y_0 e^{-a t}\), the sensitivity to the rate at a fixed time is \(-t y(t)\), while the sensitivity to the initial state is \(e^{-a t}\). The worked example in examples/ordinary-differential-equations/advanced-odes compares both computed sensitivities with these expressions. A derivative of the event time is a different calculation.

Use `odeadjoint` when the quantity of interest is a single real terminal objective and you need its gradients with respect to parameters and initial values. Supply the checked native objective callback and inspect the returned `parameter_gradient` and `initial_gradient` fields. For a trajectory sensitivity over many times, use the forward `odesens` workflow.

## Select A Related Solver

For a constant nonsingular coordinate mass matrix, see `masssolve` and the `mass` option of `odesolve`. For algebraic constraints or state resets, see `daesolve` and `hybridsolve`. For constraints at both ends of an interval, see `bvpsolve`. Use [Symbolic Computing](penta-help://topic/PENTA-symbolic) for exact coordinate expansion, and specs/research_v0_2.txt for supported sensitivity options and restrictions.
)HELP")},
