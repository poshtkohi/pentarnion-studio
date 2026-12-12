# Multiprecision least squares for rectangular systems

`mplstsq(A,B,digits)` minimizes the sum of squared residuals in each right-hand
side column. Use a closed coefficient matrix with at least as many rows
as columns, from 1 to 16 rows for real problems or 1 to 8 for complex
problems, and a matching right-hand side with 1 to 16 columns. Select 2 to 1000 decimal working digits. A rank-one precision tensor
denotes a column. Rank-two precision tensor shapes retain their matrix
orientation. Exact scalars enter the MPFR evaluator before rounding. Existing
point inputs use their stored values.

The solver factors the rounded matrix with column-pivoted Householder QR,
computes the projected right-hand sides, solves the triangular systems and
undoes the column permutation. It never forms the normal equations to obtain
the solution. The report stores the numerical rank and threshold, pivot
permutation, QR relative reconstruction defect and orthogonality defect.

The verification pass reevaluates the original exact source at guard precision
and recomputes each residual `r = Ax-b` and each stationarity vector `A^T r`.
`fit_residual_inf` and `stationarity_residual_inf` are the maxima of the column
infinity norms. `relative_stationarity_inf` is the maximum over right-hand sides
of the stationarity norm divided by
`norm(A^T, inf)*(norm(A, inf)*norm(x, inf)+norm(b, inf))`. The zero right-hand
side and zero solution give a zero normalized defect. Nonzero fit residuals
are expected for inconsistent systems.

A successful result has `outcome="least_squares_solved"`, `has_value=1` and
`verification="numerical_stationarity_checked"`. A tensor input adds
`value_tensor` on success. Numerical rank deficiency or failure of the
independent checks retains diagnostics with `has_value=0`. The kernel does
not compute a pseudoinverse. Its checks are numerical and do not supply
a forward-error enclosure for an ill-conditioned input.

For complex data, Studio evaluates the real and imaginary parts with
MPC at guard precision and applies the same QR algorithm to the real
block `[Re(A), -Im(A); Im(A), Re(A)]`. The Euclidean residual norm is
preserved and the real stationarity equation corresponds to `A^* r=0`.
Reported infinity norms, the pivot permutation and
`embedded_real_numerical_rank` refer to the real block. The complex solve
requires full rank of that block and returns complex point entries.

[Real program and worksheet](../examples/linear-algebra-and-tensors/mpfr-rectangular-least-squares) ·
[Complex program and worksheet](../examples/linear-algebra-and-tensors/complex-multiprecision-least-squares)
