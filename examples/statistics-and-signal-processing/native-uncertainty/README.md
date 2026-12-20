# Native Uncertainty

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`consistent-dae-summary-sensitivity.p`](consistent-dae-summary-sensitivity.p) | Measure sensitivity of model outputs to inputs with `modelsensitivity`. |
| [`dynamical-period-and-terminal-event-sensitivity.p`](dynamical-period-and-terminal-event-sensitivity.p) | Measure sensitivity of model outputs to inputs with `modelsensitivity`. |
| [`exact-affine-structural-identifiability.p`](exact-affine-structural-identifiability.p) | Check structural identifiability of model parameters with `structuralidentifiability`. |
| [`fitted-and-future-prediction-bands.p`](fitted-and-future-prediction-bands.p) | Check fit variability by bootstrap resampling with `fitbootstrap`. |
| [`independent-dataset-confidence-coverage.p`](independent-dataset-confidence-coverage.p) | — |
| [`known-noise-likelihoods.p`](known-noise-likelihoods.p) | — |
| [`native-parameter-prediction-propagation.p`](native-parameter-prediction-propagation.p) | — |
| [`profile-regions-and-practical-ambiguity.p`](profile-regions-and-practical-ambiguity.p) | Profile the fit over a parameter range with `profilefit`. |

## Project notes

Each .p runs independently. Every numerical model, residual/event and derivative is generated cached native code; the native Ceres/SUNDIALS modules do the solves.

Likelihood examples distinguish additive Gaussian variance, lognormal log-space variance/model median, Student-t scale squared/explicit degrees of freedom and Poisson count means. No statistical observation model is inferred from SSE. Prediction examples distinguish parameter/fitted-mean bands from future noisy observations, and pointwise bands from joint bands over a finite output grid. Coverage studies generate independent datasets and refit every one. They report both failed-interval-aware and conditional coverage with Monte Carlo uncertainty.

Practical ambiguity/profile diagnostics do not establish structural identifiability. Period summaries use a selected scalar signal and three rising level crossings, not proof of a fundamental orbit. Largest Lyapunov summaries require native explicit CVODES variational flows; DAE/mass/reset tangent substitutes are rejected. DAE final/temporal/period/event summaries use the native residual/IDAS path.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
