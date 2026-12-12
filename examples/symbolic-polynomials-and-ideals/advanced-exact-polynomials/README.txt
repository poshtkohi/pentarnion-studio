EXACT POLYNOMIALS, ROOT ISOLATION AND FIRST INTEGRALS

Run native-exact-symbolics.p or use Run All in native-exact-symbolics.pw.
These examples use the optional native symbolic-workflow module. Root isolation
and the exact rational operations run locally without the Python provider.

Polynomial operations use explicitly ordered indeterminates over Q. They reject
approximation, implicit parameter fields and algebraic coefficients. Monomial
orders are lex, grlex and grevlex. Elimination uses lex with eliminated
indeterminates listed first. The algorithm returns generators of the elimination
ideal. It leaves attainable projections and real feasibility to separate checks.

The ideal membership report contains exact quotients in original generator order
in its structured data. The square-free decomposition returns factors and their
multiplicities. Native Sturm intervals are rational, disjoint, and each encloses
exactly one real algebraic root with its multiplicity. The precision option sets
interval width and does not claim a numerical root value.

The first-integral search solves and verifies the full fixed-rational coefficient
system within its degree bound. It treats integrals differing by a constant as
the same and reports an empty basis when no nonconstant integral exists in the
ansatz. Larger degrees and symbolic parameter cases require separate work.

Discovery verification checks supplied Darboux and rational first-integral
candidates and returns their exact residuals. Rational checks keep nonzero
denominators as conditions. The invariant-ideal check certifies preservation
by reducing each generator's Lie derivative by the original ideal. A nonzero
remainder leaves invariance unresolved by this certificate.
