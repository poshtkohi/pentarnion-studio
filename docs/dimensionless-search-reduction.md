# Reducing a finite search with dimensionless groups

Use `symadvanced("reduce_dimensionless_search", D, C)` when the objective
can be expressed entirely in dimensionless groups. `D` has one row per
declared base dimension and one column per physical quantity. Each row of
`C` is a search candidate in the same quantity order. Supply exact
rational dimension exponents and strictly positive exact rational
candidate values.

The solver obtains a saturated integer kernel of `D` using the verified
Smith transformation. Each kernel column gives the exponents of a
dimensionless monomial. It evaluates those monomials in exact rational
arithmetic and groups candidates with equal values. On positive inputs, two
candidates have the same values for all dimensionless monomials precisely
when their logarithmic difference lies in the row space of `D`. Thus the
classes are orbits of positive rescaling in the declared base dimensions.

- `value` has one row per candidate and two columns. They give the one-based
  class number and the original row of its first representative.
- `group_exponents` has one column per dimensionless monomial.
- `group_values` has one row per class and one column per monomial.
- `candidate_count`, `class_count`, and `discarded_count` describe the
  reduction. A full-rank dimension matrix gives one class with an empty
  signature because there are no dimensionless groups.

Test an objective once per representative when it depends only on these
groups. If the result also depends on absolute scale or dimensional bounds,
use the membership table only for the quantities and objectives for which
that invariance is valid.

The example starts with four candidates for speed, characteristic length,
and kinematic viscosity. Two each give Reynolds numbers 20 and 30, so a
Reynolds-only search needs two evaluations. The selected kernel may use the
reciprocal of Reynolds number, which gives the same classification.

The operation accepts up to 16 dimension rows, 16 quantities, 128 candidate
rows and 256 candidate entries. Basis exponent magnitudes above 128 or
arithmetic outside the exact coefficient limits produce a resource response.
