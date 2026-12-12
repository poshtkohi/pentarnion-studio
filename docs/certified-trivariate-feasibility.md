# Exact feasibility with three coupled real coordinates

With FLINT, `symfeasible` constructs a cylindrical algebraic decomposition
for supported rational-polynomial predicates in three real variables. It
requires one coordinate in which each numerator, denominator and source
guard has degree at most two. The solver selects the lifting coordinate
automatically. The other two coordinates may enter nonlinearly, including
through mixed terms. The result can prove feasibility or impossibility on
the full real domain without a search box.

The projection records each coefficient, the quadratic discriminants, and
pairwise resultants. When a leading coefficient vanishes, the truncated
resultants cover the lower-degree polynomials on that cell. Proportionality
minors distinguish two coincident quadratic roots from one shared root.
Together these signs keep degrees, multiplicities and common-root counts
constant across each connected base cell. Root sections can therefore be
ordered throughout that cell. The native kernel uses exact algebraic
arithmetic to lift the base samples and independently isolates each
irrational coordinate by its minimal polynomial and Sturm count.

The report retains the base decomposition, projected signs, lifted
sections and sectors, and the original predicate's truth on each cell.
Source poles remain excluded after algebraic cancellation. A witness is
either a rational assignment or three exact coordinates in
`trivariate_algebraic_tuple`. The same feasibility test can remove
impossible three-parameter branches or attach a witness to a real branch
in a rational rank and consistency chart.

Inputs and projected bivariate polynomials have total degree at most six.
The exact decomposition also has limits on polynomial count, factor
count, algebraic degrees, cell count and arithmetic work. Some eligible
inputs can hit one of these limits during projection or lifting. Exceeding
a limit, lacking a common quadratic axis, or requesting more than three
fully coupled variables can leave feasibility unresolved. Independent
blocks and previously supported graph and box modes remain available.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/certified-trivariate-polynomial-feasibility)
