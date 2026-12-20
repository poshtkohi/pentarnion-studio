# Advanced ODEs and sensitivities

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Solve an ordinary differential equation with `odesolve`. |
| [`adjoint.p`](adjoint.p) | — |
| [`mass_and_times.p`](mass_and_times.p) | Solve an ordinary differential equation with `odesolve`. |

## Project notes

advanced-odes — NATIVE ADVANCED ODEs AND SENSITIVITIES

Open `project.pprj` in Studio. Run each script separately:

- `main.p` — native directional/terminal event localization, CVODES parameter and initial-state trajectory sensitivities, native dense interpolation, stored-transient exclusion and backward integration; four subplots.
- `adjoint.p` — checkpointed CVODES terminal-objective gradients with respect to every model parameter and every initial-state coordinate.
- `mass_and_times.p` — constant real-coordinate mass matrix and arbitrary exact requested observation times, with step/order controls.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
