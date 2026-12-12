# Certified nonlinear neutral delay bounds

Use `sympoly("certify_neutral_delay",F,X,options(...))` with exact
real rational data. The right-hand side may depend on physical time,
the current state, and the values and physical derivatives at
each retarded time. The solver takes a prescribed past history and
computes bounds for the continuation.

- `X` is the present-state symbol column and `time` is a distinct clock.
  Use `delayed` and `delayed_derivatives` in lag-major order, with the
  coordinates of each lag in the order of `X`.
- `F` and `lag` contain polynomials for the RHS and lag numerators.
  Supply optional `rhs_denominator` and `lag_denominator` columns to
  define rational functions. Omit either denominator option to use ones.
  The lag numerators and denominators use only the clock and present state.
- Give `history` with one row per state and one column per time piece.
  In the single-piece case this is a state column. An optional
  `history_denominator` has the same shape. `history_knots` gives the
  strictly increasing rational boundaries between columns, between
  `history_lower` and zero. Both matrices use physical time alone.
- Use exact times for `history_lower`, `upper` and maximum `step`.
  Optional `bits` sets the dyadic precision (16–80, default 40).
  `max_steps` caps accepted slabs (1–256, default 128), and
  `max_halvings` bounds trial step reductions (0–10, default 8).

The solver accepts up to sixteen states, twelve lags and thirty-two history
pieces. Individual equations can use any applicable subset of the
declared coordinates. When an RHS or lag uses more than eight active
symbols, it uses outward interval evaluation of the polynomial
expression tree. The dense route accepts polynomial expressions
with an expression-tree degree bound of at most 128. `dense_expression_count` identifies its use.

Studio checks every history denominator on its full closed piece using
exact endpoint and Sturm root counts. It differentiates by the quotient
rule and checks value and derivative equality at each shared knot. It
also checks the exact neutral equation at time zero. Undeclared symbols,
symbolic source exclusions, a history pole or an incompatible history
require a corrected input.

On each slab the solver checks denominator separation across the trial
box, lag positivity and causal availability of every retarded time. It
encloses the known past by intersecting each delayed-time interval with
the applicable history pieces and already certified slabs. Strict tube
inclusion and outward integral bounds certify the next segment and its
endpoint. Matching first derivatives makes the piecewise rational history continuously
differentiable, with locally Lipschitz first derivatives. The separated denominators and
positive causal lags allow the classical method-of-steps uniqueness
argument to apply on each accepted slab.

Every row of `value` contains two times then each coordinate's
`[state_lower,state_upper,slope_lower,slope_upper]` block. `data` retains
trial boxes, delayed arguments and endpoints. `trajectory_complete=1`
means the proof reached `upper`. Otherwise `proved_until` gives the last
certified time. In particular, an enclosure that cannot separate a
denominator from zero can leave a partial result. The prefix describes
the supplied initial-value problem over the proved time interval.

[Polynomial program and worksheet](../examples/delay-and-fractional-equations/certified-neutral-delay-bounds) ·
[Three-state rational program and worksheet](../examples/delay-and-fractional-equations/rational-neutral-delay-enclosures) ·
[Dense four-state program and worksheet](../examples/delay-and-fractional-equations/dense-neutral-delay-enclosures)

### Analytic feedback and event certificates

Set `analytic=1` to use the optional native FLINT Arb interval evaluator for compositions of `exp`, `sin` and `cos` with rational polynomial operations in the history numerators, lag and right-hand-side expressions. Use nonnegative integral powers and the declared symbol lists. History denominators can use the same analytic operations and are checked on the entire closed piece. The feedback and lag denominators may use the supported analytic operations and must separate from zero on every accepted slab.

Studio differentiates history pieces symbolically and verifies exact first jets at their joins and at time zero. It can start from a nonrational state when an exact symbolic identity proves the startup derivative and the initial lags simplify to positive rationals. It retains an outward initial state box and sets `symbolic_startup=1` for that route. The initial interval and subsequent method-of-steps ledger enclose the same initial-value problem. Expressions whose startup conditions cannot be established leave verification unresolved.

Set `events` to a column of up to eight exact expressions in the present states and clock. A slab either excludes an event, proves a unique transverse crossing, or records an unresolved interval. Exclusion uses the whole-slab event range or matching strict endpoint signs with a derivative that keeps one weak sign. An opposite endpoint sign pair and a strictly signed derivative establish a unique crossing inside the slab. The replay data retains the bracket, derivative and values used by each stored crossing certificate. `event_coverage_complete` requires the requested time interval and a classification for every pair. When grazing detection is disabled, grazing and exact slab-boundary contacts may leave event windows unresolved. For inconclusive slab/event pairs, `event_bisections` (0–8, default 3) subdivides the existing certified solution slab and bounds each subwindow from both endpoints. This can isolate two crossings inside a single solver step with matching endpoint signs. The ledger retains up to 512 candidate brackets and sets `event_report_truncated` when that storage or its work limit is reached.

[Analytic neutral history and events program and worksheet](../examples/delay-and-fractional-equations/analytic-neutral-delay-events)

### Grazing contacts on a computed trajectory

Set `event_grazing=1` to seek exact even-factor certificates in the event column. A certificate writes an event as a base raised to an even power times a cofactor. Studio proves a unique interior zero of the base by opposite strict endpoint signs and a strictly signed derivative. A singleton zero at an endpoint can also certify contact when the derivative and the other endpoint sign agree. It also proves that the cofactor stays separated from zero throughout that window. This gives one contact and fixes its side and order. The base can be an explicit analytic factor with `analytic=1`. The optional FLINT route can recover and exactly reconstruct repeated factors of expanded rational polynomials in up to four active symbols.

The optional `event_invariants` column can supply up to eight polynomial relations in the current state and clock. Studio checks that each holds at the endpoint of the initial history, at time zero, and that its exact Lie derivative, after clearing the declared right-hand-side denominators, vanishes identically. These checks hold with the delayed coordinates treated independently. The method-of-steps slabs guarantee denominator separation. Studio verifies the polynomial event reduction by multiplying the supplied invariants by its exact quotients. For example, the plain event `x` reduces to `u^2` when `x-u^2=0` is verified. A failed relation is never used to reduce the event.

`event_grazing_count` counts proved contacts separately from `event_crossing_count`. The detailed data records the contact order, cofactor sign, supporting interval bounds and any invariant reduction. Exact zeros on subdivision and solver boundaries are counted once per event when a neighboring interval verifies the derivative and cofactor. The later exact derivative route verifies selected contacts without factors or invariants. [Extended delay certificates](certified-retarded-and-neutral-delay.md)

[Grazing program and worksheet](../examples/delay-and-fractional-equations/neutral-delay-invariant-grazing)
