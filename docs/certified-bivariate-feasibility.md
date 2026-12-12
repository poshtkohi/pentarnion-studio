# Certified feasibility of bivariate polynomial predicates

With FLINT, `symfeasible(P)` can decide supported nonlinear predicates in two
real variables without a user-supplied box. It accepts Boolean combinations
of exact rational polynomial comparisons and preserves source-division guards.
The result can describe unbounded cells or isolated rational and irrational
solutions. Explicit finite boxes continue to use the separate box method.

The algorithm factors the input numerators and denominators and multiplies
the factors back exactly. Leading coefficients, discriminant resultants,
pairwise resultants and univariate factors partition the first coordinate.
On every open interval of this partition, the distinct real roots of the
vertical factors are ordered continuous sections. Their neighboring sectors
and the sections themselves have constant signs. Every exceptional first
coordinate gets its own complete lift. When that coordinate is algebraic,
the solver computes a resultant with its minimal polynomial and filters
the candidate second coordinates by exact evaluation at the selected root.
An independent Sturm count checks the rational eliminants. The calculation
uses [FLINT exact algebraic roots](https://flintlib.org/doc/qqbar/roots.html)
and [exact sign and comparison operations](https://flintlib.org/doc/qqbar/index.html).

A `complete_bivariate_real` report covers the entire plane. Its proof data
retains the projected polynomials, reconstructed factor basis, axis
sections and sectors, and each cell's original polynomial signs and truth.
A feasible cell yields a rational assignment or a pair of exact coordinates
containing their minimal polynomials and rational isolating intervals as
needed. A pole remains undefined on the affected cells, even when the
displayed expression cancels. Unknown algebra properties give partial
coverage. Read the proof in the `data` field.

Supported numerator and denominator total degree is at most six. There
are further bounds of 24 distinct input polynomials, ten irreducible
factors, 32 roots over the complex numbers per projection or lift
polynomial, 512 output cells, and algebraic evaluation and work limits.
Coordinates can have unbounded magnitude within the arithmetic resource
limits. An exceeded limit returns unknown or a standard resource
diagnostic, and cancellation is propagated. Coupled predicates with three
variables may also use [exact quadratic-fibre lifting](certified-trivariate-feasibility.md).
Independent conjunctions can use the block method below.

Multivariate rational matrix cases use this route when their affine and
graph checks leave a two-coordinate rank or consistency branch undecided.
They can remove impossible branches or retain an exact algebraic witness
and projection data in the branch's feasibility certificate.

At the top level of a conjunction, independent variable blocks can be solved
separately by the univariate, affine, graph, or bivariate methods. Clauses
within OR and NOT stay together. A complete result retains individual block
proofs and the Cartesian cell counts in factored form. An impossible block
excludes the entire conjunction, even when another block is undecided.
Independent rational witnesses combine into a rational assignment. Algebraic
ones remain exact in the witness's component proof data. Coupled nonlinear
blocks still follow the limits of their respective solver.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/certified-bivariate-polynomial-feasibility)
