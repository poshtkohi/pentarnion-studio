# Certified polynomial graphs for nonlinear feasibility and rank

Use `symfeasible(P)` for an exact real Boolean predicate with two to five
free coordinates and up to eight necessary polynomial or rational
equalities. When the equalities define a polynomial graph over one existing
coordinate, Studio reduces all comparisons and source denominator guards to
that coordinate. The chosen parameter may be unbounded or satisfy a
univariate equation. Each report retains the coordinate polynomials, the
source equations, and exact generator combinations proving equality of the
graph ideal and the original equation ideal. If the original equations
generate one, the report retains that impossibility certificate instead.

Only equations required by the full conjunction constrain the search. An
equality inside a disjunction or negation cannot be used to remove other
possibilities. The sign partition evaluates the full Boolean predicate,
including original denominator zeros, after substituting the verified graph.
For an isolated root, `isolated_algebraic_tuple` records the root polynomial,
rational isolating interval and each coordinate formula. Open sign cells
can produce a checked rational tuple. Coverage refers to the necessary
equation locus. Outside that locus the condition cannot be true.

The optional FLINT route can handle more two-coordinate predicates by
[complete bivariate projection and lifting](certified-bivariate-feasibility.md).
A nonlinear ideal outside the supported graph and bivariate classes, an
exhausted local proof budget, or excessive degree can leave the result unknown.
Explicitly supplying a box still selects the existing box subdivision
method. Finite chart cases share the univariate sign table's 32-root bound.
Exact root isolation and ideal operations need no FLINT for `symfeasible`.

The multivariate exact rational matrix operation
`sympoly("rational_system_cases",M,X,options(...))` uses the same graph
proof when its affine reductions and rational witnesses leave a branch
unresolved. It can discard impossible real rank or augmented consistency
branches, or retain an algebraic witness under `feasibility_certificate`
in the proof data. Some rank conditions can remain unresolved while their
determinantal identities are exact. The existing FLINT requirement for
multivariable rational matrix cases applies.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/certified-nonlinear-rank-loci)
