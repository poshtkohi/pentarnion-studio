# Stiff multiprecision ODE integration

Select `mpodesolve(model,initial,times,options(method="radau",...))`
for a dense, real-coordinate stiff ODE. The native solver uses the
three-stage Radau IIA collocation method of order five at the requested
MPFR precision. The checked expression tape evaluates the field and
its exact symbolic Jacobian at the collocation stages. Complete-pivot
MPFR factors solve the coupled Newton corrections and, when selected,
the implicitly differentiated tangent stages.

The accepted value comes from two implicit half steps. Their difference
from a full step gives the local error indicator without Richardson
scaling. `atol` and `rtol` default to `10^-min(floor(digits/2),12)`
for this method, with the exponent bounded below by one. The explicit
`method="midpoint"` remains the default and retains its prior tolerances.
The method report identifies `radau_iia_5` and `data` includes the
Newton iteration count. A Newton or domain failure rejects the step
and reduces its size. The recorded time and state histories retain
completed samples if a precision or step limit halts the calculation.
Local error estimates report numerical convergence.

The Radau route accepts 1–8 real states and the same exact scalar or
rank-one precision tensor inputs as the explicit MPFR solver. When
enabled, typed state and tangent outputs preserve MPFR precision across
the requested sample grid. This method covers dense ODE initial-value
problems. DAE integration, complex coordinates and dense time output
fall outside this route.

The example combines a fast coefficient of `-1000000` with a slow
increment of one from `2^100`. It checks the fast transient, damping,
and the small increment in the large state.
[Stiff MPFR example](../examples/ordinary-differential-equations/multiprecision-stiff-radau)

The numerical method is described in Hairer and Wanner's paper.
[Stiff differential equations solved by Radau methods](https://www.unige.ch/~hairer/preprints/coimbra.html)
