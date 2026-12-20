# Parallel real and Pentarnion PDE experiments

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`plan-cartesian-pde-experiments.p`](plan-cartesian-pde-experiments.p) | Planning checks native callback shape but does not compile or solve it. |
| [`paired-reaction-rate-scan.p`](paired-reaction-rate-scan.p) | Native independent PDE runs share the process CPU budget. |
| [`pentarnion-gamma-catalogue.p`](pentarnion-gamma-catalogue.p) | Every trajectory retains all five coefficients and its own immutable gamma. |
| [`parallel-two-dimensional-fields.p`](parallel-two-dimensional-fields.p) | Animate saved field samples with `animatefield`. |
| [`checkpoint-completed-pde-runs.p`](checkpoint-completed-pde-runs.p) | Re-run the companion resume script after interruption. |
| [`resume-completed-pde-runs.p`](resume-completed-pde-runs.p) | Same callback, inputs and scientific settings; scheduling may change. |

## Project notes

pdeensemble(reaction,x,initial\_rows,options(...)) handles 1D FD/P1 FE; pdeensemble2(reaction,x,y,initial\_rows,options(...)) handles structured 2D FD. The 2D initial argument can be one ny-by-nx field, or rows of flattened x-fastest fields. Real and Pentarnion states use the same solver semantics as pdesolve/pdesolve2 (RK4 or explicitly named first-order IMEX Euler).

The reaction is compiled once to a cached native DLL/SO. Every independent run has immutable parameter/gamma bindings. Outer work uses Studio's shared CPU thread budget, inner PDE work receives one CPU slot. threads=0 inherits automatic selection. Reports distinguish requested/granted/actual workers; sparse Eigen factorisation/solves are not claimed to be parallel.

Default pairing="paired" broadcasts a single initial/parameter/gamma entry, otherwise counts must match. Explicit pairing="cartesian" forms the full initial x parameter x gamma product (gamma fastest). scan=options(rate=\[...\]) forms named finite parameter domains in sorted-name order; parameter\_sets accepts one record or a tuple of explicit records. dry\_run=1 checks counts, shapes and native compatibility without compilation/integration.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
