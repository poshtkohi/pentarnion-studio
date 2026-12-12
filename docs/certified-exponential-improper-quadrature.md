# Certified exponential half-line quadrature

Use `sympoly("certify_exponential_integral",R,x,options(lower=a,rate=r))` to enclose the integral of the exact rational body `R(x)` times `exp(-r*(x-a))` from `a` to positive infinity. The lower endpoint and the positive rate must be exact real rationals.

The solver checks original domain conditions and polynomial poles on the open half-line. A nonremovable lower endpoint pole diverges with exact sign. After shifting by `u=x-a`, a dyadic cutoff is selected so the leading denominator coefficient dominates the sum of the lower terms. Beyond the cutoff the absolute rational body is bounded by a polynomial with nonnegative rational coefficients. Integration by parts gives exact integer tail moments apart from a common exponential factor. The reciprocal of a positive 64th-order Taylor sum is a proved rational upper bound for this factor. FLINT Arb independently encloses the integral from zero to the cutoff.

The two rows of `value` are the exact lower and upper endpoints of the enclosure. `tail_bound` is an exact symmetric tail radius and `exponential_tail_data` gives the denominator dominance data. With `tolerance`, `enclosed_width_not_met` means the rigorous enclosure is wider than the requested tolerance. Set `panels` or `max_tail_doublings` (0–24) to change these budgets. Integrands with a nonrational body, multiple exponential rates or oscillatory factors are outside this contract.

- [Pentarnion script](../examples/symbolic-calculus-and-series/certified-exponential-improper-integrals/combine-arb-and-exact-tail-moments.p)
- [Studio worksheet](../examples/symbolic-calculus-and-series/certified-exponential-improper-integrals/combine-arb-and-exact-tail-moments.pw)
