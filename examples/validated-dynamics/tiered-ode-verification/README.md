# Tiered native ODE verification and finite-time evidence

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Screen trajectories of a dynamical system with `discover`. |
| [`lorenz-finite-time-evidence.p`](lorenz-finite-time-evidence.p) | Screen trajectories of a dynamical system with `discover`. |
| [`weak-and-neutral-growth.p`](weak-and-neutral-growth.p) | Screen trajectories of a dynamical system with `discover`. |
| [`exclude-independent-work.p`](exclude-independent-work.p) | Screen trajectories of a dynamical system with `discover`. |
| [`checkpointed-verification-tiers.p`](checkpointed-verification-tiers.p) | Completed verification tiers are saved atomically; interrupted tiers restart. |

## Project notes

`main.p` screens two phases of a known normal-form cycle, then repeats selected original run IDs over20/40 time units with tighter native solves. It attaches phase-fixed periodic shooting/Floquet evidence and replays one exact tier. Known references: period2\*pi and transverse multiplier exp(-4\*pi).

`lorenz-finite-time-evidence.p` calculates full-state recurrence and native tangent QR spectra at40/80 time units. It independently repeats with the other CVODES method, half the QR step and tighter tolerances. All differences/flags are shown. The deliberately moderate agreement threshold is an example setting, not a universal standard of scientific validation. Tighten and extend for research. The word candidate is essential: finite observation does not certify chaos.

`weak-and-neutral-growth.p` demonstrates why a small positive exponent, or several near-zero ones, does not establish chaos or quasiperiodicity. It uses analytic growth and incommensurate linear oscillators with known spectra.

## Supporting files

- [`verification-tiers.json`](verification-tiers.json) · Data or settings

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
