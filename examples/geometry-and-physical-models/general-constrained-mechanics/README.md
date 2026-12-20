# Moving constraints, nonlinear masses and physical units

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`moving-mass-and-constraint.p`](moving-mass-and-constraint.p) | — |
| [`velocity-constraint-and-work.p`](velocity-constraint-and-work.p) | — |
| [`check-physical-dimensions.p`](check-physical-dimensions.p) | Solve an ordinary differential equation with `odesolve`. |

## Project notes

- `moving-mass-and-constraint.p` — L=(1+q^2)v^2/2, moving constraint q=t. Exact q=t, v=1 and reaction lambda=t check the state-dependent mass, moving constraint derivatives and energy supplied by constraint work independently.

- `velocity-constraint-and-work.p` — L=(v1^2+v2^2)/2 and v2=q1 use the d'Alembert velocity-constraint formulation. Exact q=(t,t^2/2) checks the trajectory and reaction-work balance. This is a velocity constraint, not a vakonomic model.

`check-physical-dimensions.p` checks native fixed-array kinetic energy units and checks a physical oscillator at the actual odesolve boundary. Dimensions are coherent SI annotations; values and compilation fingerprints remain unchanged.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
