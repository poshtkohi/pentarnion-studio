# Certify events of polynomial state-dependent lags

Use this workflow when an exact trajectory is available. For each lag,
substitute the trajectory into its time- and state-dependent expression
to obtain an exact rational polynomial of physical time. Declare the
time symbol, the closed time interval and the source breakpoint times.

```text
syms t y real;
symbolic prescribed_state=t;
symbolic lag=symsubs(t+1+(y-1/5)^2,y,prescribed_state);
record cert=sympoly("certified_delay_events",lag,t,
    options(lower=0,upper=rational("1/2"),sources=-1,bits=32));
mathdisplay(cert.value);
```

Here the delayed argument `t−lag(t)` reaches the history knot `−1` at
time `1/5` and reverses direction. The governing event polynomial is
`−(t−1/5)^2`, and the certificate establishes its double root.

Supply an unconditional exact scalar lag or vector of up to eight
lags. Each lag must have rational coefficients and degree at most
16. Supply one to 32 distinct rational source times using an exact
scalar or an exact row or column. For example, use
`symexactmatrix("[-1;-7/8]")`. Use `rational("1/3")` for an endpoint
with a fractional value. Settings reject ordinary floating-point
endpoints or sources. The width bound is `2^-bits` in physical-time
units, with a default of 32 and an allowed range of 1 to 48.

The certificate first proves strict positivity of every lag across the
entire interval using exact endpoint signs and a root count. For each
lag and source, it then forms `t−lag(t)−source`, separates endpoint roots
and isolates the remaining roots with exact Sturm counts. Square-free
factors give the multiplicities. Even multiplicity is a grazing contact
and odd multiplicity is a crossing of the extended polynomial. The
report includes identically zero pairs as continuous contacts over the
entire interval. It also distinguishes zero events on a valid interval
from an invalid lag and a calculation that hit a resource limit.

The exact matrix `value` has eight columns.

| Column | Meaning |
| --- | --- |
| 1 | One-based lag number |
| 2 | Exact source time |
| 3–4 | Open rational isolating interval, or equal endpoints for an exact boundary event |
| 5 | Root multiplicity |
| 6–7 | Signs of `t−lag(t)−source` immediately left and right of the event within the search interval. Zero means the side lies outside the search interval. |
| 8 | Ordering group |

Groups are ordered by disjoint time bounds. Events whose bounds touch or
overlap share a group. Their exact relative order or simultaneity can
remain unresolved within the group. `overlap_groups` counts groups with
more than one event. `data` includes per-lag positivity and per-pair
counts and continuous-contact diagnostics. `event_count` counts isolated
event rows with multiplicities recorded separately. The operation caps
the output at 256 rows and also uses the symbolic operation budget.

The proof concerns the supplied lag polynomials and source times. The
caller establishes that the trajectory satisfies the original DDE and
supplies any additional propagated source times to check. The numerical
`ddesolve_state` stationary search remains available when the trajectory
must be integrated. It produces numerical crossing evidence and
stationary contact candidates rather than a proof for the DDE.

[Certified event program and worksheet](../examples/delay-and-fractional-equations/certified-delay-events)
