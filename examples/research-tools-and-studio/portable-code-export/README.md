# Portable scientific code exports

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`algebra-and-shapes.p`](algebra-and-shapes.p) | — |
| [`decay-ode.p`](decay-ode.p) | Solve an ordinary differential equation with `odesolve`. |
| [`structures-and-ordered-equations.p`](structures-and-ordered-equations.p) | — |
| [`native-fitting-and-constraints.p`](native-fitting-and-constraints.p) | Fit a model by least squares with `lsqfit`. |
| [`weighted-graph-analysis.p`](weighted-graph-analysis.p) | Plot a graph using its nodes and edges with `plotgraph`. |
| [`diffusion-and-field-decay.p`](diffusion-and-field-decay.p) | Solve a partial differential equation with `pdesolve`. |
| [`pentarnion-reaction-diffusion.p`](pentarnion-reaction-diffusion.p) | Check a structured 2D periodic solution against the discrete Fourier mode of the IMEX scheme. |
| [`signal-and-statistics.p`](signal-and-statistics.p) | Check FFT round trips, Welch power, autocorrelation, covariance, quantiles and histograms. |
| [`newton-motion-and-sampled-geometry.p`](newton-motion-and-sampled-geometry.p) | Evaluate a mechanics model with `mechanics`. |
| [`events-mass-and-analytic-mechanics.p`](events-mass-and-analytic-mechanics.p) | Export with --scientific-adapters plus the chosen target BDF adapter flag. |
| [`hybrid-resets-and-reverse-costs.p`](hybrid-resets-and-reverse-costs.p) | Solve a hybrid model with event handling with `hybridsolve`. |

## Project notes

These scripts run in Studio and exercise the documented portable subset. From the release command line, choose a new output directory:

```sh
penta-export --target python algebra-and-shapes.p python-algebra
penta-export --target matlab algebra-and-shapes.p matlab-algebra
penta-export --target python --python-bdf-adapter decay-ode.p python-decay
penta-export --target matlab --matlab-ode15s-adapter decay-ode.p matlab-decay
```

Install the packages listed in each bundle's `requirements.txt` and run Python's `exported.py`. Run MATLAB's `exported.m` with its directory on the path. Each bundle contains its target runtime, licence notices, `source-map.json` and `compatibility.json`. The CLI never overwrites a directory.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
