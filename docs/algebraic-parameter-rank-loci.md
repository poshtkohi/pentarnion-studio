# Exact algebraic parameter rank and solve charts

Use `sympoly("algebraic_system_cases",A,a,options(modulus=f,lower=l,upper=u,parameters=X))`.
The coefficient field is the irreducible quotient $\mathbb Q[a]/(f)$ of
degree 2–32 with a selected real embedding. The endpoints $l,u$ are exact
rationals and isolate one real root of $f$. The original matrix contains exact
rational functions of 1–4 declared real parameters with coefficients in this
field, with up to four rows and four columns. Add an optional single
right-hand-side column `rhs=b`.

The kernel reduces coefficient arithmetic modulo $f$, preserves original
source denominator exclusions, and checks the exact row-clearing identities.
It partitions the admitted parameter domain by nonzero determinantal pivots
and retains the conditions needed for a chart in the result's `data`.
Inhomogeneous charts distinguish consistency from inconsistency by exact
augmented minors. Cramer residuals are independently checked against the
corresponding extended minors before a chart is returned.

The result's `input_domain` exclusions apply to every case. In each case,
`conditions`, `rank`, `nullity`, `augmented_rank`, and `system` are recorded.
The columns of `value` are the associated basis and particular numerators.
For a conditional chart, divide the listed `kernel_columns` by the
`kernel_free_coordinate_scale`, or the `particular_column` by its
`particular_denominator`. All indices are one-based. The
`row_multipliers` matrix stores the nonzero row-clearing factors.
The selected embedding affects which branches occur over the reals.

For one real parameter, the system decides branch feasibility by ordered-field
Sturm arithmetic after removing zeros excluded by source poles and nonzero
guards. Isolated branches report `feasible_real_root_count`, including roots
not expressible in the original coefficient field. A branch with only nonzero
conditions has finitely many excluded parameter values. To restrict the
domain, supply `parameter_intervals=B` with one row per parameter and
two exact number-field endpoints per row. Both endpoints are excluded.
The ordered-field Sturm calculation uses those endpoints and excludes
any roots on them. When every polynomial depends on at most one
parameter, the axis-wise Sturm counts give an exact proof for the entire
chart. A null count means a continuum of allowed values on that axis.

For two coupled parameters and coefficient fields through degree six, the
feasibility checker can lift the selected generator to a third variable,
restrict it to its irreducible polynomial and isolating interval, and
apply rational real feasibility. Lifted predicates must meet the documented
projection and work bounds. Real feasibility is unresolved when a
certificate or a witness cannot be obtained.
[Exact trivariate feasibility](certified-trivariate-feasibility.md)
[Open parameter interval program and worksheet](../examples/symbolic-polynomials-and-ideals/ordered-algebraic-rank-boxes)

Use `point=p` to specialize at a column of coordinates in the declared field
and obtain unscaled exact basis and particular columns. Read
`specialized_rank`, `specialized_system` and `domain_status`. An excluded point
has no cases or specialized rank. A declared containing field can supply
coordinates that are outside the coefficient field through
`specialization_field=options(...)`. Studio verifies the selected
embedding before substituting the point.
[Specialization in an extension field](algebraic-rank-extension-points.md)

This route accepts rational functions and
nonzero parameter guards plus the open interval restrictions above. General
ordered inequalities and coupled loci outside the supported projection
classes remain open. Work limits include total degree 48,
2048 terms per polynomial, 256 cases, and 768 solution columns.

[Paired program and worksheet](../examples/symbolic-polynomials-and-ideals/algebraic-parameter-rank-loci)
