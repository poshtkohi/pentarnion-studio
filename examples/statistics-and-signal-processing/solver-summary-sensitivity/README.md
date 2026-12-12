# Native ODE, map and PDE summary sensitivity

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Measure sensitivity of model outputs to inputs with `modelsensitivity`. |
| [`iterated-map-effects.p`](iterated-map-effects.p) | Measure sensitivity of model outputs to inputs with `modelsensitivity`. |
| [`reaction-diffusion-effects.p`](reaction-diffusion-effects.p) | Measure sensitivity of model outputs to inputs with `modelsensitivity`. |
| [`two-dimensional-field-effects.p`](two-dimensional-field-effects.p) | Measure sensitivity of model outputs to inputs with `modelsensitivity`. |
| [`ordered-pentarnion-map-effects.p`](ordered-pentarnion-map-effects.p) | Measure sensitivity of model outputs to inputs with `modelsensitivity`. |

## Project notes

These examples use the existing native Morris/Sobol module with native solver adapters. No interpreted ODE/map/PDE summary callback is executed per sample.

- `main.p` — exact additive ODE final-state effects; Morris\[1,2\]. Optional Sobol first/total reference\[0.2,0.8\] for independent uniform\[0,1\] parameters.
- `iterated-map-effects.p` — five native iterations; exact Morris\[5,10\].
- `reaction-diffusion-effects.p` — constant1D field; source/diffusion effects\[.1,0\].
- `two-dimensional-field-effects.p` — constant2D field; source/dx/dy effects\[.1,0,0\].
- `ordered-pentarnion-map-effects.p` — complete five-coordinate native map, preserving left multiplication j\*p while selecting one real output coefficient for analysis.

The supplied scripts are small enough for the normal interpreter/native quotas. More samples, larger spatial grids and tighter settings need explicit budgets. threads requests a shared maximum; actual threads\_used can be lower for tiny jobs. Each worker has its own native solver/state; inner PDE work stays in its one reserved slot. No separate or multiplying thread pool is created.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
