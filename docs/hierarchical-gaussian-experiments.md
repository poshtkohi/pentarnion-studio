# Shared and local effects in Gaussian experiments

Use `bayes_gaussian_hierarchical(shared_mean,shared_covariance,local_covariance,
experiments[,options])` for a linear Gaussian model of several related
experiments. Given shared coefficients β and experiment-local effects b_g,
experiment g observes

    y_g = H_g β + Z_g b_g + ε_g.

The shared prior is Gaussian with the supplied mean and covariance.
Each b_g has mean zero and the same supplied prior covariance. These
random effects are independent across experiments and independent of
the shared prior. Observation noise is independent across experiments.
Dense within-experiment noise covariances represent correlated
observations. All supplied covariances must be positive definite.

Pass a tuple of records with `shared_design=H_g`, `local_design=Z_g`,
`observations=y_g` and `noise=R_g`. Each record may have a different
number of observations. Rows of both design matrices correspond to the
same observations. The native kernel constructs the block model and
conditions it by Cholesky solves with a Joseph covariance update, using
binary64 arithmetic.

`shared_mean` and `shared_covariance` summarize β.
`local_means` has one row per experiment. The joint posterior starts
with the shared coefficients, followed by one local block per
experiment in input order. The joint covariance contains posterior
correlations within and between these blocks. `experiment_offsets`
gives the one-based start of each experiment in the stacked observation
vector, followed by the total row count plus one.

By default, the predictive mean and covariance describe an independent
measurement repeat at the observed designs with the same experiment-local
effects. For a fresh experiment, pass
`options(prediction=options(shared_design=H_new,local_design=Z_new[,noise=R_new]))`.
The new local effect is independent of the trained local effects, and its
uncertainty contributes to prediction. Omit its noise covariance to
predict the latent (noise-free) response. `prediction_scope` identifies the
chosen interpretation. The joint posterior still contains the trained
effects only.

The evidence is the normalized marginal data density under the
supplied model. Reported information gain concerns the full joint prior
and observation design. The workflow supports up to 32 experiments, 64
stacked observation rows, 64 prediction rows and 64 total coordinates.
When predicting a new experiment the coordinate limit includes its
fresh local block. Covariance hyperparameters and the linear designs
are supplied by the caller. Nonlinear mixed-effects fitting, estimated
variance components and cross-experiment observation noise lie outside
this workflow.

[Program and worksheet](../examples/inference-and-experiment-design/hierarchical-gaussian-experiments)

[Bayes Estimates for the Linear Model, Lindley and Smith](https://doi.org/10.1111/j.2517-6161.1972.tb00885.x)
