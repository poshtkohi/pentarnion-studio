# Hidden constraints in coupled differential systems

The native `sympoly("differential_characteristic_decompose", ...)` tries a
compatibility projection when the full-rank and arbitrary-free-rate charts fail.
On a candidate chart, the selected nonzero minor gives rational formulas for
the pivot rates. Substitution into the source and contact equations yields
polynomial conditions on the retained coordinates and the remaining formal
control jets.

The kernel uses exact lexicographic elimination to remove those controls and the
pivot localizer. It verifies a polynomial membership identity for each retained
equation. Multiplying each necessary retained equation by the chart pivot
extends it to the entire active locus, including trajectories on which the pivot
vanishes. The kernel adds the product and its available total derivatives, then
retries the chart search. The result exposes `hidden_constraint_rounds` and
includes the projection and its polynomial certificates in `splits`. A chart
still needs an independent proof of its source and contact identities before
it appears as a verified component.

Automatic `sympoly("dae_analytic_lift", ...)` also retries with exact total
derivatives of polynomial consequences when its initial contact search fails.
The result records those identities under `chart_certificate.contact_prolongation`.
This can verify a lift through a hidden-constraint set or give an exact
`initial_jet_mismatch` when the supplied jet violates a necessary derivative.

The [script](../examples/differential-algebraic-equations/hidden-constraints-and-free-rates/certify-hidden-constraints.p)
and [worksheet](../examples/differential-algebraic-equations/hidden-constraints-and-free-rates/certify-hidden-constraints.pw)
use the equations \(x=0\) and \(v-y=0\), with \(v=x'\), \(w=y'\), and \(c=z'\).
The consistency conditions force \(v=y=w=0\). The remaining rate \(c\) is
arbitrary. The analytic example verifies a local solution through an admissible
jet and checks rejection of a jet that satisfies the input equations alone.
A second model rules out the nonzero pivot and recovers the viable zero-pivot branch.

These paths use the existing exact rational, FLINT-enabled backend and declared
finite jet layout. The compatibility search admits up to four rounds and 24
projected-minor trials. A condition purely on the remaining control jets can
have an empty retained projection. Any branches that the verification cannot
cover remain unresolved.
