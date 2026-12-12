# Continuous linear Gaussian inference

`bayes_linear_gaussian(mean,covariance,H,observations,noise[,options])`
conditions a continuous Gaussian prior using a real observation matrix H
and positive-definite observation covariance. Dense off-diagonal
entries describe correlated errors. It returns a posterior mean and
covariance, normalized log evidence, and expected information gain in
nats. The whitened residual is the squared marginal Mahalanobis distance
of the supplied data from the prior predictive mean.

The default prediction is an independent repeat of the same observation
model. Set `prediction=H_new` to predict a linear function of the state.
Add `prediction_noise=R_new` to include independent future measurement
noise. The returned predictive covariance includes posterior uncertainty.
The implementation uses Cholesky solves and a Joseph covariance update.
Results are evaluated in binary64 for the declared conjugate model.

`bayes_gaussian_design(covariance,(options(H=H1,noise=R1),...))`
compares a finite list of Gaussian experiments by expected information
gain. The best index is one-based, with ties going to the first listed
design. Up to 64 parameter coordinates, observation rows and candidate
designs are supported within the runtime work allowance.

[Example](../examples/inference-and-experiment-design/continuous-gaussian-inference-and-design)

[Shared and local effects across experiments](hierarchical-gaussian-experiments.md)