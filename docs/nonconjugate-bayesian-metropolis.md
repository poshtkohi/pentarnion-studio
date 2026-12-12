# Nonconjugate Bayesian inference with Metropolis

`bayes_metropolis(@log_density,starts[,options(...)])` samples a
continuous target specified by a compiled native function. The function
returns the log posterior up to an additive constant. Supply one leading
real argument per sampled coordinate, followed by fixed arguments bound
in `parameters=options(...)`. Use one real output for a finite log target
or two real outputs containing the log target and a support flag. The
flag must be 0 or 1. A zero flag gives an exact support rejection. Keep
both output values finite even outside the support.

The rows of `starts` initialize separate chains. Use 2–16 chains and
1–16 coordinates. The defaults are 500 warmup steps and 2,000 retained
draws per chain. Choose `scales` for a diagonal Gaussian proposal,
`proposal_factor` for a lower triangular covariance factor with positive
diagonal, or `proposal_covariance` for a full symmetric positive-definite
covariance. The covariance route checks symmetry, factors a scaled
matrix and checks numerical reconstruction in binary64. Optional
finite `lower` and `upper` vectors constrain the target support.

The default random walk proposes a centered displacement from the
current point. A scalar factor can adapt by acceptance during warmup
and stays fixed afterward. Set `adapt=0` to use the original scale.
With `proposal_center`, proposals instead come from a single fixed
Gaussian centered at the supplied vector. This selects independence
Metropolis–Hastings and fixes `adapt=0`. The Gaussian log density at the
current point and candidate contributes the Hastings correction through
triangular solves. The reported `method` identifies the proposal kernel.
When a covariance, scatter matrix or center is supplied, `proposal_factor`
reports the unscaled lower triangular factor. `thin` controls retained draw spacing.
[Hastings’ original acceptance rule](https://doi.org/10.1093/biomet/57.1.97)

Supply integer `proposal_df` from 1 to 64 for Student t proposals. The
sampler scales each multivariate normal displacement by the square root
of the degrees of freedom divided by an independent chi-square draw.
`proposal_scatter` sets the positive-definite scatter matrix.
`proposal_factor` and `scales` can also specify its factor. A scatter
matrix remains meaningful when the proposal has infinite covariance.
Omit the center for a symmetric Student t walk with optional warmup
adaptation. Use a center for fixed independence proposals with a
Hastings correction based on the actual Student t proposal density.
`proposal_df` in the report is zero for Gaussian proposals.

[Gaussian independence example](../examples/inference-and-experiment-design/gaussian-independence-metropolis) ·
[Student t program and worksheet](../examples/inference-and-experiment-design/student-t-metropolis)

`samples` and `log_density` are ordered by chain, with one-based chain
indices in `chain`. The result includes mean, sample covariance, 5%,
50% and 95% marginal quantiles, acceptance rates, and the final proposal
multipliers. `rhat` takes the maximum of rank-normalized split and folded
split estimates. `bulk_ess` uses rank-normalized draws. `tail_ess` is
the minimum of the lower and upper 5% indicator ESS. Both ESS estimates use
paired initial positive autocorrelations and monotone truncation. A zero
diagnostic and `diagnostics_available=0` identify an undefined diagnostic.
`ess_lag_limited` identifies cases where the requested lag cap limited
the estimate. These are numerical mixing diagnostics for the sampled
chains. Their values alone cannot establish that the target is proper
or that every posterior mode has been explored.

For a predictive calculation, bind `predictive=@prediction`. The native
function receives the sampled coordinates followed by a user-selected
number of standard Gaussian innovations (`predictive_normals`). Use
`predictive_parameters` for fixed trailing arguments. Independent
predictive streams preserve the sampled parameter draws for the same
seed. Return 1–16 real output values per observation. The result carries
posterior predictive draws and their mean and sample covariance.

The solver supports up to 65,536 retained draws in total. Cancellation,
time and shared native work limits apply to sampling and prediction.
No marginal-likelihood estimate is inferred from the unnormalized target.

The example checks the sampled quartic posterior against independently
integrated moments and compares future observations with known
predictive moments. [Program and worksheet](../examples/inference-and-experiment-design/nonconjugate-bayesian-metropolis)