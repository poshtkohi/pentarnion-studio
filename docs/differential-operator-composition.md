# Exact differential operator composition

```text
sympoly("operator_compose", A, x, options(right=B))
sympoly("operator_apply", A, x, options(argument=f))
```

Each coefficient column `[a0;a1;...;an]` means the operator
`a0(x) + a1(x) D + ... + an(x) D^n`, where `D` differentiates with
respect to the declared real symbol `x`. A scalar is a multiplication
operator. Use `symexact([0;1])` to construct the derivative from a
numeric literal column. Coefficients must be exact polynomials over the
rationals in this one coordinate. Source-domain guards, unknown
coefficients and approximate data are outside this contract.

Composition applies B first, then A. In particular, D followed by
multiplication on its right gives D(x f) = f + x D(f), whereas multiplying
the derivative by x gives x D(f). The implementation accumulates exact
Leibniz coefficients and checks them independently against successive
left multiplication by D using the identity D b = b D + b'. The
result `value` is a column of the verified coefficients in ascending
derivative order. Read `left_order`, `right_order` and `result_order`
for the normalized orders. Trailing zero coefficients are removed, and
the zero operator is `[0]` with order −1.

Application differentiates an exact polynomial argument and sums the
weighted derivatives. An independent expansion on the monomials of the
argument checks the result. The report returns the exact scalar
`value`, `left_order` and the standard verification fields.

Input columns and composition are bounded by derivative order 16, with
the same coefficient, degree and work limits as the native polynomial
ring. These operations concern finite polynomial-coefficient operators.
Finding an annihilator for an arbitrary expression and general holonomic
closure remain separate operations.

[Example program](../examples/symbolic-calculus-and-series/differential-operator-composition/differential-operator-composition.p)
and [worksheet](../examples/symbolic-calculus-and-series/differential-operator-composition/differential-operator-composition.pw).
