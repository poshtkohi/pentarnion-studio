# Certified delay events along a polynomial solution

Use `sympoly("certified_polynomial_delay_events",F,X,options(...))` to
verify a supplied exact trajectory and isolate events for up to three
positive, possibly state-dependent lags. Events can refer to the
prescribed history or the verified post-zero continuation.

Supply one to three exact rational polynomial components in `F`, a
column of present symbols in `X`, and an independent time symbol in
`time`. Give one scalar polynomial or a column of lag polynomials in
`lag`. Each lag uses time and the present state. The column `delayed`
lists one block of state symbols per lag. The optional column
`delayed_derivatives` uses the same block order and specifies a neutral
equation. The clock, present states, and delayed state and derivative
symbols must fit within eight independent symbols.

Supply a polynomial column `history` on `[history_lower,0]` and another
column `continuation` on `[0,upper]`. Both use time alone. Give exact
rational time bounds and up to 32 distinct rational source times.
Use `rational("...")` for a fractional time or coefficient. Optional
`bits` (1–48, default 32) controls the absolute event interval width.

Studio checks value continuity at zero and, for neutral equations,
matching time derivatives. It proves that each lag stays positive and
that every delayed argument stays within the available history. An
exact sign partition finds every reachable combination of historical
and post-zero branches. For each such combination, the substituted
right-hand side must equal the derivative of the continuation as a
polynomial identity. In the neutral case Studio substitutes the
physical derivative of the appropriate polynomial at each delayed time.

A verified result sets `witness_verified` to 1. Its `lag_count`,
`branch_pattern_count` and `neutral_witness` fields describe the check.
The eight event columns follow [the polynomial lag-event contract](certified-delay-events.md).
They include the lag index, exact rational time bounds, multiplicity,
orientation and boundary information. Transverse, grazing and endpoint
events are covered. A failed witness yields a diagnostic. The composed
lag is limited to degree 16 and the joint sign partition, including
interval endpoints, to degree 32.

The certificate covers the supplied polynomial witness. Finding an unknown
continuation, bounding perturbations of a neutral solution, and handling
arbitrary histories require separate methods.

[Retarded program and worksheet](../examples/delay-and-fractional-equations/certified-polynomial-delay-events) ·
[Neutral program and worksheet](../examples/delay-and-fractional-equations/certified-neutral-grazing)
