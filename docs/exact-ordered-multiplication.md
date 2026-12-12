# Exact ordered multiplication equations

Use `symstructure("solve_left",A,options(multiplier=p,rhs=b))` for
`p*x=b`. Use `"solve_right"` for `x*p=b`. The algebra must have a
supplied exact rational structure table and dimension at most 16.
Supply exact symbolic elements of that algebra or exact coordinate
columns in its declared basis. The inputs must be unconditional real
rational data.

The kernel constructs the ordered multiplication operator directly from
the table and certifies the row reduction. It checks the particular
solution and every nullspace column by substituting into the original
ordered product.

- `solve_kind="unique"` returns one exact column in `value`.
- `solve_kind="affine_family"` returns every solution as `value`
  plus the span of the columns in `nullspace`.
- `solve_kind="inconsistent"` has no solution. The row vector
  `left_witness` represents a covector that annihilates the entire
  ordered multiplication image and pairs nontrivially with the target.
  The exact value of that pairing is `witness_pairing`.

Read `has_solution` before using `value`. The report retains the
`operator_matrix`, `rank`, `nullity` and multiplication `side`.

The example imports a nonassociative algebra with `u*v=v` and
`v*u=0`. For target `v/3`, the equation `u*x=v/3` has an affine
family, and `x*u=v/3` is inconsistent. It also solves
`(one+u)*x=v/3` uniquely.

[Program and worksheet](../examples/algebra-and-identities/exact-ordered-multiplication)
