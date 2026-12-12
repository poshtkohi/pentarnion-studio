# Exact affine semidefinite witnesses

Use `symadvanced("verify_affine_sdp",stack,c,options(primal=x,dual=Z))`
to check rational witnesses for the minimization problem

```text
minimize c'*x
subject to F(x) = F0 + x(1)*F1 + ... + x(n)*Fn positive semidefinite.
```

Use 1–4 variables and coefficient matrices of order 1–4. Stack the
exact symmetric coefficient matrices vertically as `[F0;F1;...;Fn]`.
The objective c and the optional primal x are exact n-by-1 columns.
The optional dual Z is an exact square matrix of the same order as
each coefficient block. Provide one or both witnesses.

The kernel checks symmetry and every nonempty principal minor of the
primal slack and the dual witness, with exact rational determinants.
A negative minor reports its one-based row indices and value. A
primal feasible point gives an upper bound c′x. A dual feasible
witness satisfies `<Fi,Z>=c(i)` for each i and gives a lower bound
`-<F0,Z>`. The brackets denote the entrywise inner product.
The report exposes the exact dual residual column. A failed witness
leaves any independently valid bound from the other side available.

For two feasible witnesses, the exact duality gap is compared with
`<F(x),Z>`. A positive gap reports certified bounds. A zero gap
triggers an exact matrix check `F(x)*Z=0` and certifies optimality of
the supplied witnesses. The diagnostic `value` is the primal slack
when supplied, otherwise the supplied dual matrix. The
`primal_feasible` and `dual_feasible` flags distinguish diagnostics from
certified bounds. This route verifies supplied witnesses.
Search, numerical SDP solving and infeasibility proofs require separate
operations.

[Program and worksheet](../examples/optimization-and-control/exact-affine-sdp-witnesses)
