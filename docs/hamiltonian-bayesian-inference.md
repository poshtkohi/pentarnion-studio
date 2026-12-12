# Hamiltonian posterior sampling

`bayes_hmc(@log_density, starts[, options(...)])` samples a smooth
real-coordinate posterior with Hamiltonian Monte Carlo. Supply
a compiled target with one leading real argument per sampled
coordinate. The native automatic derivative supplies the gradient.
As in [Metropolis](nonconjugate-bayesian-metropolis.md), extra arguments
can use `parameters`, the target may return an optional support flag,
and `lower` and `upper` can supply hard limits. The target and
gradient must be finite on the interior. Crossing an explicitly
excluded point rejects the current trajectory.

Each chain resamples Gaussian momentum with a fixed diagonal
`mass`, then takes a randomly selected number of leapfrog steps
between 1 and `leapfrog_steps` (default 12, allowed 1 to 128).
`step_size` defaults to .1. The Metropolis acceptance correction
uses the full kinetic and potential energy difference.
`adapt=1` adjusts the step size during warmup toward
`target_acceptance` (default .8), then fixes the retained kernel.
Set `adapt=0` to keep the supplied step size. This uses a fixed
diagonal metric and bounded randomized integration lengths.
[Neal, MCMC using Hamiltonian dynamics](https://arxiv.org/abs/1206.1901)

Draws, predictions, and rank-normalized split diagnostics follow the
Metropolis report conventions. The final per-chain step sizes and
divergence counts are in `hmc_step_size`, `hmc_divergences` and
`hmc_warmup_divergences`. The sampler rejects paths with nonfinite
momentum or position, or absolute energy error above 1000. Explicit
support rejections are counted separately. Reported diagnostics
describe the sampled chains. Posterior probabilities and moments
remain simulation estimates.

## Hierarchical Gaussian observations

`bayes_hierarchical_hmc(observations, groups, starts[, options(...)])`
uses the same sampler with a native analytic target. It accepts 2 to
64 observations and consecutive one-based group labels, with at least
two groups. The model is
\[
 y_i = \alpha + e^\ell z_{g(i)}+\epsilon_i,\qquad
 z_g\sim N(0,1),\qquad
 \epsilon\sim N(0, D R D),\quad D_{ii}=e^{(H\beta)_i}.
\]
The inferred group scale \(e^\ell\) controls pooling of the
group intercepts. `noise_design` specifies \(H\), defaulting to one
intercept column. `noise_correlation` specifies the symmetric,
positive-definite residual correlation \(R\), defaulting to the
identity. \(R\) is held fixed while the conditional covariance
changes with \(\beta\). The analytic score of the binary64 model
includes the log-determinant scale term and the correlated quadratic
term. The correlation is factored once before sampling.

Coordinate columns in starting rows, draws, and predictions are
\([\alpha,\ell,\beta_1,\ldots,\beta_b,z_1,\ldots,z_G]\), up to
16 coordinates. Independent Gaussian priors for the first \(2+b\)
coordinates use `prior_mean` and `prior_scales`. Default means
are zero and default scales are 10 for \(\alpha\) and 1 for the
remaining coordinates. A predictive callback may recover group means
as \(\alpha+e^\ell z_g\). This model uses a shared intercept with group
deviations, a supplied residual correlation, and log-linear noise
scales.

The [program](../examples/inference-and-experiment-design/hamiltonian-bayesian-inference/sample-correlated-hierarchical-posterior.p)
and [worksheet](../examples/inference-and-experiment-design/hamiltonian-bayesian-inference/sample-correlated-hierarchical-posterior.pw)
fit a differentiable nonconjugate target and a hierarchical model
with two groups, correlated errors and a noise covariate.
