# Multiprecision GMRES for sparse and matrix-free operators

`mpsparsegmres(I,J,V,b,digits[,options(...)])` solves a real or complex sparse
square system with one right-hand side. Supply unique, one-based sparse
coordinates. Unlike the conjugate-gradient route, this solver supports
nonsymmetric operators. A Jacobi preconditioner is available when each
diagonal entry is present and stays nonzero at both precisions.

`mpoperatorgmres(F,X,b,digits[,options(...)])` applies a homogeneous linear symbolic vector `F` to the ordered vector of
symbols `X`. For complex data the linearity check is in the paired real and
imaginary coordinates, which admits real-linear conjugating actions. The
solver checks that each partial derivative is independent of the coordinates,
that the action vanishes at the origin and that there are no coordinate-dependent
domain restrictions. The linear operator
runs from a compiled expression tape on live MPFR values. It never
materializes a dense matrix. Both routes accept `preconditioner="none"`
or `"jacobi"`. The matrix-free real operator differentiates its diagonal
entries. A complex real-linear operator differentiates and inverts each
2 by 2 real/imaginary diagonal block. A missing or singular block is
rejected at working and guard precision.

The native kernel uses restarted GMRES with two passes of modified
Gram–Schmidt and incremental Givens rotations. Set `restart` from 1
to 64, limited by the order of the system. Set `max_iterations` from
1 to 10,000. Both routes default to no preconditioner. They accept
2 to 1,000 working digits and up to 2,048 sparse rows and 12,000 stored
entries, or up to 128 matrix-free coordinates. Resource limits can
reduce coverage for large requests.

Each restart independently rebuilds the original residual at 48
additional bits. Read `converged`, `iterations`, `restarts`,
`restart_dimension`, `outcome`, `input_residual_inf` and
`relative_residual_inf`. A result converges only if the rebuilt residual
satisfies `norm(b-F(x),infinity) <= max(atol,rtol*norm(b,infinity))`.
The result can be an unconverged iterate when the solver reaches a
limit or detects a breakdown. The residual is a numerical check.
A precision RHS tensor supplies a point `value_tensor` alongside the symbolic
`value` column. Complex solutions use MPC point cells. The optional MPC backend
evaluates sparse coefficients and right-hand sides directly above diagnostic
precision. MPFR Arnoldi iterations then act on the interleaved real and imaginary
coordinates while storing only the supplied sparse entries or symbolic action.
For a complex problem, `restart_dimension` counts real Arnoldi directions and
the independently rebuilt residual uses the maximum complex modulus, as
reported by `diagnostic_norm`. Sparse Jacobi divides by each complex diagonal
using MPC.


`mpsparsebicgstab` and `mpoperatorbicgstab` accept the same inputs and
run stabilized biconjugate gradients. They store a fixed number of work
vectors. The `restart` option sets the number of iterations before
refreshing the residual and recurrence. `bicgstab_breakdown` indicates
that the recurrence could not continue and the rebuilt original residual
did not meet tolerance. The independently rebuilt residual governs
convergence for either solver or preconditioner.

[Block Jacobi and BiCGSTAB programs and worksheets](../examples/linear-algebra-and-tensors/multiprecision-preconditioned-krylov)

[Complex program and worksheet](../examples/linear-algebra-and-tensors/complex-multiprecision-krylov)

[Program and worksheet](../examples/linear-algebra-and-tensors/multiprecision-krylov-actions)
