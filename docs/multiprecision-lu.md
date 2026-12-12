# Complete-pivot multiprecision LU

Use `mplu(A,digits)` for a real square matrix of order 1 to 16 at
2 to 1,000 decimal working digits. The operation also accepts a rank-two
real precision tensor. The native MPFR factorization selects the largest
available pivot by magnitude and uses nearest-even rounding.

The lower factor `l` has a unit diagonal. The upper factor `u` can have
zero pivots. The one-based vectors `row_permutation` and
`column_permutation` are in factor order. In Studio notation,
`A(row_permutation,column_permutation)` is reconstructed as `l*u`.
Tensor inputs also return `l_tensor` and `u_tensor`.

The solver independently reevaluates the source matrix at 48 guard bits
above the working precision. `input_residual_inf` is the matrix
infinity norm of the difference between the permuted reevaluated input
and the factor product. `working_residual_inf` measures reconstruction
of the rounded working matrix. `relative_residual_inf` compares the
input residual with the input infinity norm. `factors_valid` reports
whether it meets the numerical `quality_threshold`.

`nonzero_elimination_pivots` counts nonzero pivots at working precision.
`estimated_numerical_rank` counts pivots exceeding the scale-aware
numerical rank threshold. A singular or numerically rank-deficient
matrix can still return usable factors. The diagnostics concern point
precision and do not certify exact rank or forward error. If the
residual check fails, the result retains candidate factors with
`factors_valid=0`.

The example independently checks both permutations, reconstructs a
singular matrix, and compares precision-dependent rank on a small
exact perturbation.

[Program and worksheet](../examples/linear-algebra-and-tensors/multiprecision-lu)
