# Exact second-order associative deformation

Use `symstructure("associative_deformation", A, Phi)` with an exact
rational algebra of dimension 1 through 3. In the `n`-by-`n²` matrix
`Phi`, rows give output basis coordinates and columns give ordered
input pairs, with the right input varying fastest. A quoted matrix
via `symexactmatrix` keeps rational coefficients exact.

Let `mu` denote the given product and `phi` the direction. The operation
tests associativity of the formal product

```text
mu + t phi + t^2 psi  (mod t^3).
```

It first checks every base associator, then the coefficient of `t`. For
a valid first-order direction, the coefficient of `t²` has a linear part
in `psi` and a quadratic defect from `phi`. The solver treats the latter
as the negative right-hand side of the exact linear correction system.

| Outcome | Evidence |
| --- | --- |
| `non_associative_base` | An exact nonzero entry in `base_defect`. |
| `invalid_first_order_direction` | The nonzero `first_order_defect` prevents lifting the supplied direction. |
| `second_order_lifted` | `value` gives one exact correction, independently substituted into the associator coefficient of order two. |
| `second_order_obstructed` | `left_witness` annihilates the correction matrix and `witness_pairing` is its nonzero product with the negative quadratic defect. |

The defect matrices have one row per output component and one column
per ordered input triple, with the last index varying fastest. The
entries of `left_witness` follow this output-row-major flattening. The
correction matrix uses the same ordering as the supplied direction.
`linear_rank` identifies the rank of the exact second-order system when
that system is reached. The engine checks the exact row transforms and
the returned correction or inconsistency certificate.

The operation tests the supplied associative direction through order
two. It allows the unit to move. Equivalence under coordinate change,
prescribed-unit constraints and higher-order lifting are separate.
The example uses an exact dual-number direction induced by an
infinitesimal change of basis and a separate zero-product obstruction.

[Program and worksheet](../examples/algebra-and-identities/associative-deformation)
