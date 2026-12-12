# Extended retarded and neutral delay certificates

Use `sympoly("certify_retarded_delay",F,X,options(...))` for dynamics
depending on time, the present state, and state values at one or more
positive causal lags. Its settings use the same names as
[neutral delay bounds](certified-neutral-delay-bounds.md). Supply
`delayed` in lag-major order and omit `delayed_derivatives`. History
pieces must join continuously. Their first derivatives may differ at
knots and at time zero. Each piece is a rational function or a guarded
elementary expression. The optional `analytic=1` route uses FLINT Arb
for `exp`, `sin` and `cos` in the history, lag and feedback.
Explicit rational or elementary denominators must stay separated
from zero on every verified input enclosure.

The same causal method of steps handles retarded and neutral feedback.
It enforces positive lags and bounds the delayed arguments inside the
prescribed or already computed past before accepting a slab. The
`post_zero_slabs` count identifies slabs that use some computed past.
The solver retains the longest verified prefix if it cannot prove the
next step. A retarded history must be locally Lipschitz because
state-dependent delay evaluates it at a variable argument. The piecewise
analytic history in this interface has that property on each pole-free
closed piece, and equality of adjacent values preserves it across knots.

## Neutral history and system size

`certify_neutral_delay` verifies continuous first history derivatives
at knots and exact initial compatibility. With `analytic=1`,
`history_denominator` may contain `exp`, `sin` and `cos`
and must be separated from zero over each whole closed piece by
outward interval subdivision. Rational polynomial denominators
continue to use exact Sturm checks. Quotient derivatives and exact
cross-multiplied jet comparisons retain the guarded history
semantics.

Both solvers support 16 states, 12 lags, 32 history pieces and up to 256
verified steps, subject to the work allowance and inclusion checks.
The symbolic `value` table contains at most 4,096 entries and reports
`value_truncated=1` when capped. The full accepted-slab ledger stays
in `data` and `slab_count` reports its size.

## Factor-free contacts from exact derivatives

Set `event_jet_order` between 2 and 6 with an `events` column.
Optionally supply a column of up to eight rational `event_contact_times`
to split the event search without changing integration steps.
Regular subdivision also considers its exact boundary times.
Studio seeks a proved zero of the original event and of all lower
total derivatives at an exact time on the enclosed trajectory. It
requires exact point information for any state dependence that
does not cancel. It then bounds the first nonzero total derivative
strictly above or below zero on a window adjoining that point.
Taylor's theorem verifies uniqueness and the event sign on that side.
Studio combines separately verified left and right signs to classify
an interior contact as grazing or crossing. At a nonsmooth join the
orders may differ. A one-sided proof contributes to
`event_one_sided_count` and `event_jet_count` without classifying a
crossing or grazing event. A small nonzero residual or an interval
merely containing zero cannot establish the exact zero-jet conditions.

For derivatives using delayed states or slopes, each active argument
must remain in one smooth prescribed history piece over the
certified slab. Time-only events and fields without active delayed
arguments in the relevant jets can be checked on later slabs.
The elementary range verification supports at most four active
symbols across the highest derivative and its domain guards.
Uncertified candidates retain an unresolved classification.
The certificate ledger gives contact order, derivative enclosure and
support window. The `event_jet_count` field distinguishes this
method from factor and invariant certificates.

[Program and worksheet](../examples/delay-and-fractional-equations/extended-certified-delay)
