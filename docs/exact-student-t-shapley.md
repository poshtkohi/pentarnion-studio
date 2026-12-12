# Exact Shapley effects for Student t inputs

Use `sympoly("shapley_student_t", f, X, options(scatter=S,dof=nu[,mean=m]))`
to attribute the variance of a real quadratic polynomial response. Supply
one to five distinct real input symbols, a symmetric positive-definite
rational scatter matrix, rational degrees of freedom greater than four
and an optional rational location column. The default location is zero.
The covariance of the input is `nu/(nu-2) * S`.

```p
syms x y real;
record s=sympoly("shapley_student_t",x^2,[x;y],
    options(scatter=symexactmatrix("[1,0;0,1]"),dof=6));
mathdisplay(s.effects);
```

The input uses a common scale representation `X=m+sqrt(W) G`, with
`G` a centered Gaussian of scatter `S` and `W=nu/U` for an independent
chi-square variable `U` with `nu` degrees of freedom. The shared scale
makes the inputs dependent even for diagonal scatter.

For an observed subset of size `s` with centered observation `z`,
the conditional mean of the full centered input is
`S_:O * inv(S_OO) * z`. Its conditional covariance is the Schur
complement of the observed block multiplied by
`(nu+z' inv(S_OO) z)/(nu+s-2)`. Conditioning therefore leaves the
expected response as a quadratic polynomial in `z`.

If that conditional polynomial is `a+b'z+z'Bz` and the marginal scatter
is `C`, put `m1=nu/(nu-2)` and `m2=nu^2/((nu-2)*(nu-4))`.
The respective exact mean and variance are

```text
a + m1 tr(B C)
m1 b' C b + 2 m2 tr(B C B C) + (m2-m1^2) tr(B C)^2
```

Studio checks the conditional mean against the unconditional mean, the
empty and full subset variances, nonnegative Shapley marginal variance
gains and the sum of the allocations. `explained_variances` lists the
subset variances in binary mask order, starting with the empty subset.
`variance_contributions` gives absolute units, and `effects` gives
the normalized shares. A constant response has zero contributions
and `has_effects=0`.

In the example, `Var(x^2)=45/4` and `E[x^2|y]=(6+y^2)/5`.
The second input receives a normalized share of `1/50` through
the common scale. [Program and worksheet](../examples/statistics-and-signal-processing/exact-student-t-shapley)
