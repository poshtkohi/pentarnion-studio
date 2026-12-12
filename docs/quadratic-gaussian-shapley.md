# Shapley effects for quadratic Gaussian responses

`shapley_gaussian_quadratic(mean,covariance,linear,quadratic)` attributes
the variance of `Y=b^T X + X^T A X`, where `X` is
jointly Gaussian with the supplied mean and covariance. `linear` is `b`
and `quadratic` is the symmetric matrix `A`. An interaction coefficient
of `a` for `X_i X_j` is entered as `a/2` in each symmetric matrix
position. An additive response constant has no effect.

The inputs can have different means and variances. The positive-definite
covariance can contain correlations of either sign. Studio uses Gaussian
conditioning for each subset `S` and computes the closed-form variance
of `E[Y | X_S]` from the second and fourth Gaussian moments.
The interaction and mean shift both contribute. The `2^d` subsets are
enumerated for `1 ≤ d ≤ 10` within the work allowance.

The result gives `effects`, unnormalized `variance_contributions`,
`response_variance`, `subsets`, `efficiency_residual` and
`monotonicity_defect`. Computation uses binary64 Cholesky solves and
closed-form moments, with no sampling. An ill-resolved covariance
or a constant response produces a diagnostic.

The attribution measures how much observing a variable explains under
the stated joint distribution. A correlated proxy can have a nonzero
effect even when the response has no explicit term in that variable.
The implementation assumes a joint Gaussian input and a specified
quadratic response. For a purely linear response, the larger
`shapley_gaussian` workflow covers up to 12 inputs.

[Program and worksheet](../examples/statistics-and-signal-processing/quadratic-gaussian-shapley-effects)

[Isserlis, Gaussian product moments](https://doi.org/10.1093/biomet/12.1-2.134)
[Song, Nelson and Staum, Shapley effects with dependent inputs](https://users.iems.northwestern.edu/~nelsonb/Publications/SongNelsonStaum.pdf)
