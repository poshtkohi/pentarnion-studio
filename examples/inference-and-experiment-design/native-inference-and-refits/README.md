# Parallel native refits, likelihood profiles and bootstrap bands

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`parallel_multistart.p`](parallel_multistart.p) | Independent Ceres fits use outer workers; each inner fit receives one CPU slot. |
| [`profile_known_noise.p`](profile_known_noise.p) | Synthetic IID Gaussian observations have explicitly chosen variance .01. |
| [`bootstrap_fitted_mean_bands.p`](bootstrap_fitted_mean_bands.p) | Pairs bootstrap assumes IID observation pairs. |
| [`moving_block_refits.p`](moving_block_refits.p) | A declared residual block length retains local dependence within sampled blocks. |
| [`unidentifiable_profile.p`](unidentifiable_profile.p) | Profile the fit over a parameter range with `profilefit`. |
| [`checkpoint_bootstrap.p`](checkpoint_bootstrap.p) | Creates a new completed-task ledger. |
| [`resume_bootstrap.p`](resume_bootstrap.p) | Check fit variability by bootstrap resampling with `fitbootstrap`. |
| [`live-parallel-refit-models.p`](live-parallel-refit-models.p) | Every iterate comes from native Ceres; only observation/plotting runs in Studio. |

## Project notes

Native inference and parallel independent refits (roadmap6B/C and1A initial adapter)

Examples: `parallel_multistart.p`, `profile_known_noise.p`, `bootstrap_fitted_mean_bands.p`, `moving_block_refits.p`, `unidentifiable_profile.p`. Run `checkpoint_bootstrap.p` once to create its new ledger, then `resume_bootstrap.p`. An existing ledger is never overwritten implicitly; explicitly choose resume=1 or overwrite\_checkpoint=1. Interrupted fits restart from recorded initial values, while completed tasks are reused. This is not serialization of Ceres internals.

Accepted syntax:

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
