# Newton refinement within a selected real number field

Automatic `ramified_series` can continue past a multiple real algebraic
root. It retains the field generator and its rational isolating interval,
expands the translated curve in that generator's power basis, and builds
the next Newton polygon from the nonzero field coefficients.

For a nonlinear edge it computes the field norm resultant, isolates the
real candidate roots, and checks them at the selected real field embedding.
Each recovered generator expression must satisfy the original edge exactly.
Outside the norm bound the solver can still verify rational roots by
intersecting the root equations of each generator coordinate.
For a simple final edge the solver checks every returned coefficient
by exact substitution modulo the defining field polynomial.

For `(y^2-2)^2-16*x^2=0` the first edge has double roots `g=±sqrt(2)`.
After the shift, the next edge has roots `±g` in the same field. The
first three coefficients of every supported series have the form
`g, ±g, -g/2`. A change to `-24*x^2` requires adjoining
`sqrt(3)` and is reported unresolved.

The selected field still has degree at most eight and the optional
norm computation is limited to degree 32. The embedding search is
bounded. A correction requiring a field extension or rejected by the
bounds can remain unresolved. The examples also cover rational
corrections after a repeated algebraic root.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/algebraic-newton-refinement)
