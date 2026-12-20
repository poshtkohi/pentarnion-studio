# Native fold, Hopf and period-doubling point refinement

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

For a worksheet, open its `.pw` file and choose **Run All**.

## Included examples

| Script | Worksheet | What it demonstrates |
| --- | --- | --- |
| [`main.p`](main.p) | — | Follow a branch of equilibria with `continueequilibrium`. |
| [`moving-equilibrium-hopf.p`](moving-equilibrium-hopf.p) | — | Refine a bifurcation candidate with `refinebifurcation`. |
| [`hopf-criticality-and-cycle.p`](hopf-criticality-and-cycle.p) | [`hopf-criticality-and-cycle.pw`](hopf-criticality-and-cycle.pw) | Hopf criticality and its emerging orbit. |
| [`two-parameter-fold-curve.p`](two-parameter-fold-curve.p) | [`two-parameter-fold-curve.pw`](two-parameter-fold-curve.pw) | Follow a fold curve across two model parameters. |
| [`four-dimensional-flip.p`](four-dimensional-flip.p) | — | Refine a bifurcation candidate with `refinebifurcation`. |
| [`pentarnion-fold.p`](pentarnion-fold.p) | — | Refine a bifurcation candidate with `refinebifurcation`. |
| [`resume-two-parameter-fold-curve.p`](resume-two-parameter-fold-curve.p) | [`resume-two-parameter-fold-curve.pw`](resume-two-parameter-fold-curve.pw) | Compare uninterrupted and checkpointed runs, including the saved oriented tangent and adaptive predictor step. |

## Project notes

- `main.p` — true equilibrium arclength branch plus separate augmented-Newton fold refinement. The analytic point is x=mu=0 with nonzero left-null parameter and quadratic coefficients. Generated native AD2 supplies the entire corrector.

- `moving-equilibrium-hopf.p` — the equilibrium moves with mu. The correct eigenvalue crossing is1.5; using only the fixed-state J\_mu would give the wrong answer. Native Hessians supply the missing J\_x\*(dx/dmu) term. Criticality/first Lyapunov coefficient is explicitly uncomputed; there is no hidden third-derivative claim.

- `four-dimensional-flip.p` — independent autonomous normal form with an exact2\*pi cycle. Its simple transverse multiplier is-exp(2\*pi\*mu), so the crossing occurs at mu=0 with derivative-2\*pi. Native tangent flow, full-state closure and phase are refined together. The augmented corrector uses explicitly documented centered differences of that native flow; crossing h/h2 agreement is printed. The Floquet crossing alone does not establish cubic criticality/emerging branch.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
