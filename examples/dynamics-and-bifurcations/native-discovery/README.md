# Native ODE discovery and matched ordered forces

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Run an ensemble of ordinary differential equations with `odeensemble`. |
| [`matched-forces.p`](matched-forces.p) | Screen trajectories of a dynamical system with `discover`. |
| [`ordered-work.p`](ordered-work.p) | Solve an ordinary differential equation with `odesolve`. |
| [`catalogue-preflight.p`](catalogue-preflight.p) | — |
| [`selected-headless-images.p`](selected-headless-images.p) | Screen trajectories of a dynamical system with `discover`. |

## Project notes

- `main.p` — existing ODE definitions, explicit finite/sampled domains, dry-run counts, native shared-kernel parallel ODE experiments and selected-run replay/plotting.
- `catalogue-preflight.p` — 242 normalized nonzero signed ternary directions,58,564 ordered A/B pairs and117,128 matched paired-model runs before other factors.
- `matched-forces.p` — small explicitly matched positive-strength sample for B\*(q\*q) and (B\*q)\*q. The physical state includes all five q and all five v coordinates.
- `ordered-work.p` — optional explicit work-integral augmentation, including both ordered products and their commutator. Native regression checks the exact constant-real-mass identity in a genuinely noncommuting test.

Candidate IDs are one-based and deterministic: gamma, Cartesian parameter combination, initial row. The first declared parameter varies fastest. Runtime parameters/options do not change the compiled equation structure. Context gamma is immutable inside each integration and is stored with every run. Replay yields real coordinate columns plus gamma metadata, avoiding workspace-context ambiguity.

Finite-time labels are evidence only: bounded\_over\_horizon, equilibrium\_candidate, recurrent\_candidate, periodic\_candidate, threshold\_reached, timeout, numerical\_failure, inconclusive. This stage does not certify chaos, global boundedness, fundamental periods or orbital stability. Use periodicorbit and Lyapunov tools separately and study horizon/tolerance convergence.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
