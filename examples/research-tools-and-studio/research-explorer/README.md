# Research Explorer generated reproducible workflows

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`real_oscillator.p`](real_oscillator.p) | Solve an ordinary differential equation with `odesolve`. |
| [`finite_time_chaos.p`](finite_time_chaos.p) | Analyze Lyapunov growth for a dynamical system with `lyapunov`. |
| [`native_curve_fit.p`](native_curve_fit.p) | — |
| [`oscillator_parameter_sweep.p`](oscillator_parameter_sweep.p) | Run an ensemble of ordinary differential equations with `odeensemble`. |
| [`pentarnion_bracketing_ode.p`](pentarnion_bracketing_ode.p) | Solve an ordinary differential equation with `odesolve`. |
| [`pde_heat_explorer.p`](pde_heat_explorer.p) | Solve a partial differential equation with `pdesolve`. |
| [`pentarnion_pde_explorer.p`](pentarnion_pde_explorer.p) | Solve a partial differential equation in two spatial dimensions with `pdesolve2`. |
| [`pentarnion_geometry_explorer.p`](pentarnion_geometry_explorer.p) | Evaluate geometric quantities in a coordinate chart with `chartgeometry`. |
| [`real_geometry_explorer.p`](real_geometry_explorer.p) | Evaluate geometric quantities in a coordinate chart with `chartgeometry`. |
| [`newton_mechanics_explorer.p`](newton_mechanics_explorer.p) | Evaluate a mechanics model with `mechanics`. |
| [`lagrangian_mechanics_explorer.p`](lagrangian_mechanics_explorer.p) | Evaluate a mechanics model with `mechanics`. |
| [`hamiltonian_mechanics_explorer.p`](hamiltonian_mechanics_explorer.p) | Evaluate a mechanics model with `mechanics`. |

## Project notes

Open View &gt; Research Explorer in Studio. It complements the existing Map Explorer with ODE simulation, finite-time tangent diagnostics, native model fitting and bounded native discovery experiments. Opening/resetting the panel, editing a table, moving a parameter slider or generating a preview never runs scientific code. Run / Recompute explicitly submits checked .p source to Studio's single shared worker. Cancel uses that same worker and Ctrl+C remains available.

The Model table accepts real/Pentarnion state names, initial expressions and ordered derivative expressions; every Pentarnion state retains five coordinates. Parameters are runtime values. The solver tab controls the method, output times, tolerances, wall budget, CPU thread cap and tangent settings. The fitting tab uses a scalar/Pentarnion model expression, initial parameter guesses and pasted numeric observations. Objective/Jacobian work is compiled through the existing native fitting engine; live history uses its existing OutputFcn observation interface.

Discovery offers one selected real parameter interval with an explicit sample count, complete flat real initial-state rows, a run cap and optional checkpoint, resume and explicit overwrite choices. Preflight generates discoverplan without running the ensemble. Completed results support stable run-ID replay, sampled status filtering and numeric CSV/XLSX export. Candidate status names are finite- horizon evidence, not claims of certified boundedness, periodicity or chaos.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
