# Native Chaos Workflows

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`initial-condition-basin-candidates.p`](initial-condition-basin-candidates.p) | Two stable equilibria of x' = x-x^3. |
| [`native-derived-history-and-parameter-heatmap.p`](native-derived-history-and-parameter-heatmap.p) | Screen trajectories of a dynamical system with `discover`. |
| [`near-zero-spectrum-torus-candidate.p`](near-zero-spectrum-torus-candidate.p) | Two independent rotations with incommensurate analytic frequencies. |
| [`parameter-dependent-lyapunov-curve.p`](parameter-dependent-lyapunov-curve.p) | — |

## Project notes

Run each descriptively named .p independently in Studio. All equations and derived numerical functions compile to cached native DLL/SO callbacks; changing parameter values does not alter the structural cache key.

- `initial-condition-basin-candidates.p` — deterministic finite-tail labels, explicit escape/failure/unresolved/pending masks and unconditional/conditional fractions.
- `parameter-dependent-lyapunov-curve.p` — parameter catalogue, full ordered spectra, longer/tighter convergence tiers, completed-tier checkpoint and a curve.
- `near-zero-spectrum-torus-candidate.p` — the finite-time quasiperiodic candidate category on an analytically known two-frequency rotation.
- `native-derived-history-and-parameter-heatmap.p` — native force/associator norms, return-error history, parameter-grid heatmap, supplied units and safe filenames.

These are numerical candidates and sampled fractions, not proofs of chaos, attractor existence, global boundedness, torus topology or global basin measure. No automatic units are inferred from a user's algebra or equation.

## Supporting files

- [`decay-verification.json`](decay-verification.json) · Data or settings

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
