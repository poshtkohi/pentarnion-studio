# Exact matrix spaces and certificates

Use `symadvanced("exact_matrix", A[, options(rhs=b)])` with closed exact
rational coefficients. Use `sympoly("quadratic_matrix", A, r,
options(radicand="2",embedding="positive_real"[,rhs=b]))` with exact
coefficients in the named nonsquare rational quadratic field. The declared
generator selects a real or imaginary embedding; `radicand` can be an
integer or an exact rational string. Use `symexact` or exact symbolic
expressions for coefficients. A supplied right-hand side is one matching
column vector.

The result's `value` is the reduced row echelon form. `row_basis` and
`left_nullspace` store basis vectors as rows, while `column_basis` and
`nullspace` store them as columns. `row_transform * A` reproduces the
reduced form, and the inverse row transformation is checked. If supplied
(b) is consistent, `particular` is a verified solution and adding any
right nullspace combination yields every solution. For inconsistency,
`inconsistency_witness` is a row vector whose exact product with (A) is
zero and whose product with (b) is nonzero. The report includes ranks,
the one-based pivot columns in `data`, and the discovered solution kind.

Analysis supports 1–16 rows and columns, with a 4096-bit limit on each
canonical rational coefficient component, plus the host work/cancellation
allowance. A resource-limit or unsupported report offers no certificate.
There is no floating-point rank tolerance or conversion of symbolic
parameters to this exact field.
