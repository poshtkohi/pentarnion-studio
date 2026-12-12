# Shapley effects for a linear Gaussian response

Use `shapley_gaussian(coefficients,covariance)` to partition the variance of
a scalar linear response `Y = beta' * X + intercept`. The inputs `X` have
a joint Gaussian distribution with the stated covariance matrix. Their means
and the intercept do not affect the variance. Supply a real coefficient
vector of length 1 to 12 and a symmetric positive-definite covariance of
matching size. Shapley effects are undefined for a constant response.

For an input subset S, let `c = covariance * beta`. The explained variance
is the variance of the conditional mean of Y given its inputs in S. It equals
`c_S' * covariance_SS^(-1) * c_S`. The implementation evaluates this
expression using a Cholesky factor rather than forming an inverse. The
contribution of input i averages the increase in explained variance from
adding i over all input orderings. A subset of k inputs excluding i has
weight `1 / (d * binomial(d-1,k))`, where d is the full input count.

The result gives a column vector of normalized `effects` and a column
vector of `variance_contributions` in squared response units, both in
input order. `response_variance` is the total response variance and
`subsets` counts all subsets, including the empty and full sets. The
empty set has zero explained variance and the full set explains all of it.
All subset weights are used deterministically, with no sampling error.
The matrix factorizations and reported values use ordinary floating-point
arithmetic. `monotonicity_defect` is the largest computed decrease in
the explained variance fraction. Roundoff-scale decreases are treated as
zero when accumulating the effects. `efficiency_residual` reports the
computed sum of the normalized effects minus one. Large numerical
violations produce a diagnostic.

Correlated inputs share predictive information. An input with zero coefficient
can therefore have a nonzero effect. These effects describe the specified
joint distribution and scalar linear response, without determining causal
influence. See the [script](../examples/statistics-and-signal-processing/correlated-gaussian-shapley-effects/correlated-gaussian-shapley-effects.p)
and [worksheet](../examples/statistics-and-signal-processing/correlated-gaussian-shapley-effects/correlated-gaussian-shapley-effects.pw)
for an analytic two-input calculation.

The number of subsets grows exponentially. All work runs through the existing
Gaussian native work allowance and cancellation mechanism.
