# Native hybrid resets, saltation sensitivities and adjoints

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Solve a hybrid model with event handling with `hybridsolve`. |
| [`moving-terminal-event.p`](moving-terminal-event.p) | Solve a hybrid model with event handling with `hybridsolve`. |
| [`fixed-time-hybrid-adjoint.p`](fixed-time-hybrid-adjoint.p) | Evaluate adjoint sensitivities for a hybrid model with `hybridadjoint`. |
| [`pentarnion-section-reset.p`](pentarnion-section-reset.p) | Solve a hybrid model with event handling with `hybridsolve`. |
| [`simultaneous-sections-and-priorities.p`](simultaneous-sections-and-priorities.p) | Equivalent sections share one crossing time, so native AD derivatives exist. |
| [`running-event-and-moving-terminal-costs.p`](running-event-and-moving-terminal-costs.p) | Evaluate adjoint sensitivities for a hybrid model with `hybridadjoint`. |
| [`stiff-nonlinear-arkode-sensitivities.p`](stiff-nonlinear-arkode-sensitivities.p) | Solve a hybrid model with event handling with `hybridsolve`. |

## Project notes

- `main.p` — falling body, one localized impact and native restitution reset. It shows event-time derivatives, the saltation matrix and fixed-time sensitivities. Each continuous plotting epoch is drawn separately. hybridval selects exact pre/post states and Hermite-interpolates inside an epoch without bridging a reset.

- `moving-terminal-event.p` — stops after the reset and contrasts derivatives at the moving event time with fixed-time post-reset derivatives. They must not be interchanged in objectives or fitted observations.

- `fixed-time-hybrid-adjoint.p` — native terminal objective with TRUE checkpointed CVODES reverse integration on each smooth epoch. Covectors cross resets through Xi^T; parameter gradients include Bp^T\*lambda. It is not a renamed forward dot product. Native running/event costs and moving-terminal boundaries are illustrated in `running-event-and-moving-terminal-costs.p`. The event cost is once per localized group at its original pre-reset state. Implicit DAE consistency/projection derivatives remain separate.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
