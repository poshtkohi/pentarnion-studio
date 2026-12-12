# Periodic shooting, Floquet stability and arclength branches

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Refine a full-state cycle and continue it through a runtime parameter. |
| [`equilibrium_fold.p`](equilibrium_fold.p) | True continuation passes a fold by tracking arclength, not parameter alone. |

## Project notes

Open `project.pprj`; run `main.p` or `equilibrium_fold.p` in Studio. The numerical commands also work in penta-run; omit figure/plot statements for headless use.

periodicorbit(model, initial, options(...)) refines the initial full real state and positive period with Newton shooting plus a phase condition. Each Pentarnion state contributes all five coordinates. Supply every declared fixed parameter: parameters=options(mu=1.0,...). Optional state\_scale is a positive vector in declaration/coefficient order; period\_scale is positive. They scale shooting coordinates/closure and the phase condition. Physical and scaled closure and amplitude are reported separately. Phase direction defaults to the native RHS at phase\_reference (default initial); a zero phase direction is invalid.

The monodromy is generated through native analytic tangent dynamics, not finite differences of sampled trajectories. The multiplier closest to 1 is identified as the autonomous neutral mode. Stable/unstable evidence requires convergence, the neutral error within stability\_tolerance, and a transverse spectral gap. Extra unit-modulus modes remain inconclusive. A numerically closed trajectory does not establish its fundamental/minimal period or rigorous orbital stability. Equilibrium-like negligible scaled amplitude is not accepted as a nontrivial cycle. A singular Newton corrector or failed line search returns nonconvergence.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
