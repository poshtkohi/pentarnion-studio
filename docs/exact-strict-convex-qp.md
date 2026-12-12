# Exact strictly convex quadratic programming

Use `symadvanced("strict_convex_qp",Q,c[,options(inequalities=G,bounds=h)])`
for the exact rational problem

```text
minimize  x'*Q*x/2 + c'*x
subject to G*x <= h
```

Q must be symmetric positive definite of order 1–4. Supply a
matching linear column c. G may have up to eight rows, with a
matching bound column h. Omit both for an unconstrained solve.
Use `symexactmatrix` to supply closed rational matrices.

The solver checks positive definiteness exactly. It starts with the
unconstrained working set and then enumerates sets of up to n
inequalities in increasing size and row order. A singular working
set is skipped. For each full-rank working set, the exact KKT system
provides a candidate. The kernel substitutes that candidate independently
in the original problem and checks primal and dual feasibility,
stationarity and complementary slackness. Positive definiteness and
these checks certify the unique global minimizer, returned as
`value`. The report also gives the objective, multipliers, slacks,
and stationarity residual. `working_set` and `tight_indices` give
JSON arrays of one-based rows. Redundant tight rows can have zero
multipliers and lie outside the working set.

Set `max_candidates` from 1 to 163. The default covers every set in
the declared dimensions. A candidate stop reports `candidate_limit`.
A fully attempted search without a verified KKT witness reports
`no_kkt_witness` and `search_complete=1`. Both states leave the
optimum unavailable. Separate host work and rational coefficient
limits still apply. This interface gives optimum certificates for
strictly convex QPs. General LP, semidefinite Hessians, semidefinite
programming and independent infeasibility certificates require other
routes.

[Program and worksheet](../examples/optimization-and-control/exact-strict-convex-qp)
