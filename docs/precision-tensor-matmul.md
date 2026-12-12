# Precision tensor matrix product

`matmul(A,B)` contracts rank-two dedicated precision tensors of shapes
`[m,k]` and `[k,n]`, returning a tensor of shape `[m,n]`. Rows and
columns use ordinary matrix indexing and tensor storage stays
column-major. Each dot product accumulates in increasing inner-index
order, with no complex conjugation.

Two `bigint` inputs give `bigint` output and mixed exact inputs
promote to `rational`. Point inputs promote to `mpreal` or
`mpcomplex`, with complex taking priority. The highest stored
working precision governs the point computation. Equal maximum
precisions with different rounding policies use `nearest_even`.
Operands round to the chosen working precision, and each native
point multiplication and subsequent addition uses its rounding mode.

Each operand and result is limited to 4096 entries and each call
to 65536 scalar products. Existing coefficient, retained storage,
work and cancellation bounds apply. MPFR is required for real point
products and MPC is additionally required for complex point products.
Ordinary matrix `matmul` retains its existing numerical backend and
settings. The dedicated precision overload takes two tensor inputs.

The example verifies an exact rational contraction involving `2^100`
and compares the native point product of `[10^60,1,-10^60]` at two
working precisions.
[Precision tensor product examples](../examples/linear-algebra-and-tensors/precision-tensor-matrix-product)
