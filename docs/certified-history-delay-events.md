# Certified crossings in the prescribed-history phase

Use `sympoly("certified_history_delay_events",F,X,options(...))` with
one to three real states and one strictly positive lag. Supply exact
rational polynomial expressions for the right-hand side `F`, ordered
present symbols `X` and delayed symbols `delayed`, time symbol `time`,
history column `history` and lag `lag`. The history depends only on time.
The lag depends only on time and the present state. The solver starts
at time zero with the state set by the history at zero.

Supply exact `history_lower < 0`, `upper > 0` and a vector of up to
eight distinct history source times. Rational fractional settings use
`rational("...")`. The kernel substitutes the history evaluated at
`t − lag(t,X)` into the right-hand side. The ordinary differential
problem obtained this way represents the DDE only while the delayed
argument stays in `[history_lower,0]`. Every accepted flow slab
verifies that condition and strict lag positivity.

The solver encloses the trajectory and its delayed-time function
throughout each flow slab. It excludes a source if the function's
range excludes it. Two strict endpoint signs and a strict sign for the
total derivative certify the existence and uniqueness of one crossing
when the endpoints are on opposite sides. The same derivative with
equal strict endpoint signs proves exclusion. Subdivision can reveal
multiple crossings with equal signs at the endpoints of the original
interval. Each row of `value` gives lower time, upper time, source time
and direction (`1` for increasing, `−1` for decreasing).

The proof report retains unresolved slab/source pairs and the exact
time through which the history-domain trajectory has been validated.
`coverage_complete` requires both a verified trajectory through the
end and certified outcome for every source and slab. Near tangencies,
crossings on subdivision boundaries, enclosure growth and integration
after the prescribed-history phase can remain unresolved. The default workflow
does not advance the history beyond time zero. For supplied exact lag
maps, the separate polynomial event operation also proves multiplicity
and grazing.

The initial mesh limits interval growth before event subdivision.
Optional controls are `bits` (64–512, default 128), `pieces` (1–128,
default 32), `max_depth` (0–16,
default 10) and `max_steps` (1–2048, default 512). The working and
cancellation budgets also apply.

[Verify a polynomial continuation past the history junction](certified-polynomial-delay-events.md)

## Propagate the unknown trajectory

Set `propagate=1` to continue when delayed arguments become positive.
The computation starts from the prescribed polynomial history. It stores
a validated solution tube, derivative bounds and endpoint boxes for
each accepted interval. Later slabs query those past boxes and intersect
forward and backward derivative bounds from the past endpoints. Thus
subsequent steps can use previously verified solution values without
requiring a supplied positive-time continuation.

Each new slab proves that its lag is strictly positive and that every
possible delayed argument belongs to the prescribed or previously
certified interval. The slab must pass a Picard inclusion and a strict
Lipschitz contraction test. The endpoint is the intersection of an
integral bound and a second-order Taylor bound. The history and computed
trajectory are continuous through their junction and Lipschitz over
the certified past. Piecewise derivative enclosures support the
integral remainder across that junction.

In this mode the distinct exact source times may lie in
`[history_lower,upper)`. Strict monotonicity and opposite endpoint
signs certify a unique transverse event. Adjacent unresolved slabs with
the same strict derivative sign can be combined to prove a crossing at
an interior mesh boundary. Contacts and near-zero derivatives remain
unresolved if interval bounds cannot classify them. If the integration
stops early, `proof_report` retains the certified time, final state
enclosure and stopping reason. `post_zero_slabs` counts accepted slabs
with at least one corresponding delayed-time interval strictly positive
throughout. The propagated mode supports one to three states and up to
three lags. Supply a vector for `lag` and an ordered vector for `delayed`,
listing a full delayed state for each lag before listing the next lag's
state. Source times apply to every lag. A multi-lag report adds a fifth
event column for the one-based lag number and groups rows by lag and
source. `lag_count` records the total. Neutral equations and automatic
certification of non-transverse contacts are outside this integrator's
contract.

[Prescribed-history program and worksheet](../examples/delay-and-fractional-equations/certified-history-delay-events)
[Propagated-delay program and worksheet](../examples/delay-and-fractional-equations/certified-propagated-delay-events)
[Method of steps by Shampine and Thompson](https://www.researchgate.net/profile/Skip_Thompson/publication/228884162_Delay_Differential_Equations/links/00b49518820874537e000000/Delay-Differential-Equations.pdf)