# Native Continuation Refinement

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`automatic-fold-refinement-and-stability-plot.p`](automatic-fold-refinement-and-stability-plot.p) | Equilibria satisfy mu=x^2; the analytic fold is (mu,x)=(0,0). |
| [`automatic-hopf-refinement.p`](automatic-hopf-refinement.p) | Follow a branch of equilibria with `continueequilibrium`. |
| [`automatic-period-doubling-refinement.p`](automatic-period-doubling-refinement.p) | — |

## Project notes

Each .p demonstrates a normal form with an independent analytic crossing. Fold: mu=0,x=0. Hopf: mu=0,angular frequency1. Period doubling: mu=0, physical cycle period2\*pi and critical Floquet multiplier-1.

auto\_refine compiles/reuses native equation and AD2/variational callbacks. The original branch and candidate flags survive every failed refinement. branch.markers links every attempt to its candidate row and source interval. branchplot renders stable/unstable/inconclusive segments and accepted crosses.

Hopf/period-doubling cubic criticality, fundamental orbit periods and folds of cycles are not inferred by these augmented correctors; see the exact contract.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
