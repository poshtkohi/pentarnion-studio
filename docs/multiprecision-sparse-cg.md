# Native sparse conjugate gradients in multiple precision

`mpsparsecg(I,J,V,b,digits[,options(...)])` solves a real sparse square
system with one right-hand-side column. `I` and `J` contain the one-based
row and column of each entry in `V`. The dimension comes from `b`.
Provide each diagonal and both members of each symmetric off-diagonal
pair. Coordinates may be unordered and must be unique. The values and RHS
can be exact symbolic vectors or real precision tensor vectors. Parse
decimal coefficients from exact strings when their original decimal
precision matters.

The solver works on positive-diagonal, symmetric and weakly row-diagonally
dominant systems. It requires at least one strictly dominant row per
connected component, including isolated diagonal entries. The off-diagonal
radius is summed with upward rounding. This condition implies positive
definiteness of the checked matrix because the quadratic form is a sum of
edge squares and the strict rows eliminate the nullspace. General SPD
matrices can fall outside this accepted family.

The iteration stores only sparse entries and vectors. The default Jacobi
preconditioner divides each residual coordinate by its diagonal. Set
`preconditioner="none"` for unpreconditioned CG. Set `max_iterations`
from 1 to 10,000. The default is four times the matrix order, capped at
10,000.

Convergence uses `norm(b-A*x,infinity) <= max(atol,rtol*norm(b,infinity))`.
The solver independently reevaluates the supplied data with 48 guard bits
and rebuilds this residual from the returned point iterate. If the
recurrence passes before the independent residual, it restarts with the
fresh residual. Read `converged` and `input_residual_inf`. The report also
provides `relative_residual_inf`, `residual_threshold`, `iterations` and
`restarts`. An iteration limit or numerical breakdown can return the
current iterate with `converged=0`. The residual check is numerical and
does not bound forward error.

Use 2 to 1,000 working digits, at most 2,048 rows and 12,000 coordinates.
The default absolute tolerance is zero. The default relative tolerance is
10 to the power of minus the larger of one and `digits-6`. The work
budget may limit larger calculations.

[Program and worksheet](../examples/linear-algebra-and-tensors/multiprecision-sparse-cg)
