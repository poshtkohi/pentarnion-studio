# Rational isomorphism for unital algebras of dimension two

Use `symstructure("search_isomorphism",A,B,options(scope="rational_unital_2d"))`
with two exact rational two-dimensional tables. Studio checks a declared unit
or recovers it from the left and right identity equations in the supplied
coordinates.

For a unit `u`, choose any basis vector `v` independent of `u`. Subtract
half the trace of left multiplication by `v` times `u`, to obtain
a trace-zero generator `w`. Studio checks both the zero trace and
the relation `w^2=d*u` exactly. Multiplication in the basis `u,w`
is determined by `d`. A unital algebra isomorphism preserves
the trace of left multiplication by similarity, so it maps the
one-dimensional trace-zero subspace by a nonzero rational scale.
A map exists precisely when both squares vanish or their ratio is a
nonzero rational square. The computation tests exact integer squares of
the reduced numerator and denominator and needs no integer factorization.
[Discriminants and the monoid of quadratic rings](https://msp.org/pjm/2016/283-2/pjm-v283-n2-p.pdf)

The returned outcome is `certified_isomorphism` or
`no_rational_isomorphism`. On success `value` gives one map, with
its columns in target coordinates in source-basis order. The existing
verifier checks both inverse identities, every ordered basis product
and the two units. The `data` record includes the trace-zero generators,
squares, and the scale or the exact obstruction. A missing unit in the
mathematical table, or any dimension other than two, lies outside
this scope. `max_nodes` remains available for `signed_permutation`.

[Program and worksheet](../examples/algebra-and-identities/rational-unital-2d-isomorphism)
