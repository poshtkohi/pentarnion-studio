# Exact continuous-time state-space analysis

Use `symadvanced("linear_state_space",A,B,C[,options(feedthrough=D,frequency=w)])`
for the real continuous-time model `x'=A*x+B*u`, `y=C*x+D*u`.
Declare closed exact rational matrices with 1–4 states, 1–4 inputs
and 1–4 outputs. D defaults to an exact zero matrix. The result
preserves the four matrices as typed fields.

`value` is the controllability matrix `[B,A*B,...,A^(n-1)*B]`.
`observability_matrix` stacks `C,C*A,...,C*A^(n-1)`. Their exact
ranks come from independently checked row reductions. `minimal=1`
requires both ranks to equal the state count. These are structural
properties of the supplied realization.

The exact Lyapunov test separates `hurwitz_certified` from
`not_hurwitz`. A Hurwitz certificate exposes `stability_metric`
and permits unique infinite-horizon Gramians. The Gramian equations
are `A*P+P*A'=-B*B'` and `A'*Q+Q*A=-C'*C`. The kernel verifies
both equations, symmetry, and agreement of their ranks with the
controllability and observability matrices. A stable nonminimal
realization can have singular positive-semidefinite Gramians.

Supply a signed rational angular frequency w, as an exact scalar or
rational source string. The kernel solves the real block equivalent
of `(i*w*I-A)*Z=B` and checks both real identities. It returns the
exact real and imaginary matrices of `C*Z+D` when the resolvent is
invertible. A singular resolvent is reported separately and leaves
the point response unavailable. This test does not analyze
cancellations or certify a transfer pole. A nonsingular frequency
point can be checked even for a non-Hurwitz realization.

[Program and worksheet](../examples/optimization-and-control/exact-linear-state-space)
