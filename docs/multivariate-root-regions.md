# Exact multivariate parameter regions for quadratic and cubic roots

Use `sympoly("quadratic_root_partition",[a;b;c],P)` or
`sympoly("cubic_root_partition",[a;b;c;d],P)` with an ordered symbol
column `P` of two to four real parameters. Coefficients must be exact
rational functions of these parameters. To classify one point, supply
`options(rhs=point)` with a closed exact rational column in the same order.

Studio accounts for every admitted parameter value using disjoint conjunctions
of polynomial sign tests. It first partitions at the coefficient denominators
and source restrictions. This retains exclusions before any cancellation. It
then partitions at the leading coefficients and applies the exact quadratic
and cubic discriminant rules, including multiple roots and degree loss to
quadratic, linear, constant or identically zero equations.

The five columns of `value` give degree, distinct real roots, distinct complex
roots including the real ones, maximum multiplicity and admission. Use `-1`
for the first four columns of an admitted zero polynomial and `-2` for an
excluded point. The `data` field contains the parameter order plus each region's
polynomial guards, category and feasibility evidence. Guard relations `lt`,
`le`, `eq`, `ne`, `ge` and `gt` compare their polynomial with zero. The
guarded regions are a cover by root counts. A region may contain several
connected components.

A rational witness is independently checked with a square-free Sturm count of
the resulting polynomial. Rows of `rational_samples` start with the one-based
region number, then give the sample coordinates in order. For an algebraic
slice witness, `data` identifies one varying coordinate, a fixed rational value
for the other coordinates and an exact isolating interval and defining
polynomial in the varying coordinate. A Sturm sign check on that slice proves
that the region is nonempty. An inconclusive witness search keeps the region
and increments `unresolved_regions`. The flag `feasibility_complete` indicates
whether every retained nonempty region has a witness. The native work limit
also applies. This method classifies counts without a general multivariate
real-feasibility solver.

A single parameter still uses the original real-line Sturm partition.
[Program and worksheet](../examples/symbolic-polynomials-and-ideals/symbolic-multivariate-root-regions)
