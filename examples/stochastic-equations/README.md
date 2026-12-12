# Stochastic Equations

Simulate Itô diffusions, compare numerical schemes on shared Brownian paths and examine how coordinate changes and sampling affect the results.

## Start here

| Project | What to explore |
| --- | --- |
| [Geometric Brownian motion](geometric-brownian-motion/) | Run `geometric-brownian-motion.p` to sample exact transitions and check their analytical moments. |
| [Coupled scalar Itô refinement](coupled-ito-refinement/) | Compare Euler and Milstein path errors against the exact geometric solution on shared Brownian drivers. |
| [Coupled linear Itô steps](coupled-linear-ito-steps/) | Simulate a mean-reverting process on paired coarse and fine grids and compare sample and analytical moments. |
| [Multivariate and algebra-valued Itô refinement](multivariate-ito-refinement/) | Couple vector Brownian drivers and compare grid hits with bridge-corrected passage probabilities. |
| [Sampled SDE threshold passage](sampled-sde-threshold-passage/) | Run `first-hit-and-wilson-interval.p` to find first hits at sample times and account for paths that never reach the threshold. |
| [Exact Itô coordinate transformation](exact-ito-coordinate-transform/) | Compute the corrected drift and covariance after a nonlinear coordinate change. |
| [Stratonovich drift conversion](stratonovich-drift-conversion/) | Convert a Stratonovich equation to its Itô form and check that they agree when driven by the same noise. |

Open the chosen project's `project.pprj` in Studio, select a script and choose **Run File**.

[All example categories](../README.md)
