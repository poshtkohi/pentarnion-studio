# Exact Sylvester and continuous Riccati equations

Use `symadvanced("sylvester",A,B,C)` to solve `A*X+X*B=C` over Q.
A and B are exact real square matrices of orders n and m from 1 to 4.
C is n by m. Use `symexactmatrix` for exact matrix data. Excluded source
conditions, variable or approximate entries, and nonrational numbers
fall outside this calculation.

The kernel verifies the row reduction of the full linear operator.
It substitutes the particular solution and each homogeneous direction in
the original equation. `value` is the n-by-m particular solution for
`unique` or `affine_family`. Each column of `directions` packs one
n-by-m homogeneous matrix with the column index of X changing fastest.
For `inconsistent`, the returned `inconsistency_witness` W satisfies
`A'*W+W*B'=0` and its entrywise pairing with C is exactly the nonzero
`witness_pairing`. `operator_rank` and `free_count` refer to the
linear operator on the n*m unknown entries.

Use `symadvanced("verify_continuous_riccati",A,B,options(weight=Q,control_weight=R,candidate=P))`
to verify a supplied rational candidate for

```text
A'*P + P*A - P*B*inverse(R)*B'*P + Q = 0.
```

The state and control dimensions are each 1–4. If A is n by n and B
is n by m, Q and P are symmetric n-by-n matrices, and R is symmetric
positive definite m by m. The kernel verifies the gain equation
`R*gain=B'*P` over Q and returns `closed_loop=A-B*gain`. The report
`value` is the exact equation residual. `solution_verified=1` means
every residual entry is zero. The exact linear Lyapunov check then
distinguishes a `stabilizing_solution` from a `nonstabilizing_solution`.
A Hurwitz closed loop returns its exact positive-definite Lyapunov
matrix in `lyapunov`. The verifier accepts a supplied candidate and
does not synthesize a Riccati solution or assert LQR optimality.

[Program and worksheet](../examples/optimization-and-control/exact-sylvester-and-riccati)
