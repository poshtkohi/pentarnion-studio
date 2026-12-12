# State-dependent retarded delay equations

```text
ddesolve_state(@rhs,@lag,history,
    options(duration=T,step=h,min_delay=lower,max_delay=upper,...))

ddesolve_state(@rhs,(@short_lag,@long_lag),history,
    options(duration=T,step=h,min_delay=[lower1,lower2],
        max_delay=[upper1,upper2],...))
```

Each lag τ_i depends on physical time and the current state. The solver
forms the delayed states `x(t - lag_i(t,x(t)))` and passes them to the
native RHS as `rhs(real t,current,past1,past2,...)`. The delayed-state
order matches the order of the lag handles. Each state and the RHS
result use the same declared real, complex, Pentarnion or algebra scalar
type. The state width is at most 32 real coordinates. A single lag
uses scalar bounds. A tuple of up to eight lags takes one real lower
bound and one real upper bound per lag, given in row or column vectors.
All RHS arguments share the 128-coordinate compiled callback limit.

Every native lag takes real time and the current state, and returns
one real lag. Bind trailing RHS arguments with `parameters=options(...)`.
Use `delay_parameters=options(...)` to share lag arguments, or pass
a tuple such as `(options(base=.625),options(base=1.125))` to bind
different arguments to each lag.

Use a positive duration and satisfy `0 < step <= min_delay(i) <= max_delay(i)`
for each lag. The integration runs from `t0` to `t0+duration`, with zero
as the default start. The fixed RK4 steps are at most the requested
step. All delayed arguments refer to the supplied history or completed
steps. Every lag is evaluated and checked against its own bounds at each
stage and at each accepted endpoint. Both midpoint stages have the same
physical time and can have different present states and lag values.
A delayed-time map can move backward or forward. The model's bounds
should hold throughout the relevant time and state domain. The solver
checks the callback evaluations it uses.

The history spans `t0-max(max_delay)` to `t0`. Give at least two
uniform history rows with one real column per state coordinate.
Pentarnion histories can also use one Pentarnion entry per row. A native
history function starts with real physical time and returns the same
state type. The function is sampled using `history_samples` and optional
`history_parameters`. The default is two samples. History interpolation
is piecewise linear. Completed solution intervals use cubic Hermite
interpolation.

The output `t` has the accepted sample times. The `lags` matrix has
one column per lag in callback order. The row vectors `lag_lower_bounds`
and `lag_upper_bounds` retain individual bounds, and `lag_count`
gives the number of lags. The scalar `delay` gives the initial value
of the first lag. `minimum_delay` is the smallest lower bound and
`maximum_delay` is the greatest upper bound. `lag_evaluations`
counts all lag calls across all stages. `lag_cache_key` lists the
compiled cache keys in callback order separated by newlines, and
`lag_cache_hit` is true when every lag callback was reused. `step_size`
is the largest step taken. Use `max_steps` and `max_native_operations`
to reduce the host limits.

A lag can cross history knots or previously nonsmooth points. Their
crossing times depend on the solution. In the default fixed-grid mode,
the solver reports the initial derivative jump and records `t0` as the
a-priori potential breakpoint.

## Aligning steps to delayed-time events

Set `align_events=1` to stop at numerical crossings of history knots,
`t0`, and previously aligned events. An interior history knot is treated
as a potential breakpoint even when the adjacent sampled slopes agree.
Every accepted event becomes a possible source for later events.

For each reachable source, the solver scans the proposed interval using
`event_scan_substeps` equally spaced panels (default 8, range 1–64).
Each probe evaluates the delayed arguments using a shortened RK4 step from
the current accepted state. A sign-changing panel or a landing at a
sampled source creates a candidate event. Bisection uses the same
shortened-step approximation, so the chosen node is integrated
directly. All trial steps refer only to the completed solution and
history because the proposed step does not exceed any lag lower bound.
The first event truncates the step. The solver resumes over the
remainder and groups simultaneous events within its time tolerance.

`event_tolerance` is a positive elapsed-time tolerance at most one
quarter of the requested step. The default is 1e-10 times the lesser
of 1 and the requested step. Floating-point time resolution can widen
the effective tolerance. `events` has rows [physical event time,
one-based lag index, physical source time]. Every time in its first
column is an accepted sample and is included in `potential_breakpoints`.
`event_count` counts ledger rows and `events_aligned` identifies the
integration mode. The legacy mode reports zero events. With alignment
enabled, `rhs_evaluations` and `lag_evaluations` include trial steps.
Inserted steps and the event ledger count against the resource bounds.

By default, `event_search="bracketed"` targets bracketed crossings and
sampled landings. The time tolerance applies to the numerical trajectory.
Integration error, history interpolation and solution regularity also
affect event accuracy.

## Searching for stationary contacts and hidden pairs of crossings

With `align_events=1`, select `event_search="stationary"` to evaluate the
retarded-time slope in each scan panel. Studio computes
`1 - d(lag)/dt` by differentiating the native lag in the `(1, y')`
direction, holding its parameters fixed. Here `y'` is the RHS evaluated
at the numerical state. It follows up on sampled zeros
and sign changes of the slope, then searches each side of the located
turning point for source crossings. This can find two crossings when the
panel endpoints lie on the same side of the source. A stationary value
sufficiently close to a source can become an aligned contact candidate.
This includes a grazing contact at which the argument reverses direction.
For evidence of a crossing, the two lag arguments must still bracket
the source. Differences at the stationary point within its rounding band
are classified as contact candidates. An argument that starts within
that rounding band immediately after a recorded contact supplies no
new sign evidence for the same source. Subsequent segments are still
searched for later crossings. The slope is an approximation of
the retarded trajectory's derivative through directly integrated probe
states. It need not equal the exact step-length derivative of RK4.

`event_contact_tolerance` sets the positive residual threshold in
retarded-time units. The default is 1e-10 times the lesser of 1 and the
requested step, with a floor for floating-point rounding. This threshold
is independent of `event_tolerance`, which controls time bracketing.
The `event_evidence` matrix follows `events` row for row in stationary
mode and has columns `[code, absolute residual, bracket width]`. Code 0
means a sampled landing, code 1 a numerical sign bracket, and code 2 a
stationary contact candidate within the residual tolerance. The latter
uses the derivative bracket width. An exact sampled zero has width zero.
The evidence refers to the located probe before simultaneous events are
grouped at a common accepted time. `event_rate_evaluations` counts the
lag derivative requests. The new option and evidence are independent of
whether the lag list has one or multiple callbacks.

A near miss inside the residual tolerance can register as a contact
candidate. The search assumes meaningful lag derivatives, samples a
finite number of panels, and supplies no validated root enclosure or
completeness certificate. Multiple extrema between slope samples can
remain unresolved. Reduce the maximum step and vary the scan resolution
when studying rapidly varying delayed arguments or nearly coincident
events.

[Stationary-contact and hidden-crossing examples](../examples/delay-and-fractional-equations/unbracketed-delay-events)

When an exact trajectory is available and its composed lag maps are
rational polynomials, [certify the event set](certified-delay-events.md)
with `sympoly("certified_delay_events",...)` over a closed interval.

The state-dependent propagation equation is discussed in the authors'
chapter [Delay Differential Equations by Shampine and Thompson](https://www.researchgate.net/profile/Skip_Thompson/publication/228884162_Delay_Differential_Equations/links/00b49518820874537e000000/Delay-Differential-Equations.pdf).

[Event-aligned program and worksheet](../examples/delay-and-fractional-equations/event-aligned-state-delays)

[Two-lag program and worksheet](../examples/delay-and-fractional-equations/multiple-state-dependent-delays)

[Single-lag program and worksheet](../examples/delay-and-fractional-equations/state-dependent-delay-feedback)
