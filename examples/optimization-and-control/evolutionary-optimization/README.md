# Native evolutionary optimization

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Evolve a discrete-time model with `evolve`. |
| [`pentarnion_and_log.p`](pentarnion_and_log.p) | Evolve a discrete-time model with `evolve`. |

## Project notes

Open `project.pprj` and run `main.p`. It exercises all four algorithm families, including both jDE/iDE parameter-adaptation variants. Four scalar searches have the independent optimum \[0.25,-0.5\], objective zero. The script checks error, reuses the same native callback with a changed runtime parameter, explicitly refines a candidate with existing NLopt LBFGS, and plots convergence histories.

The second figure shows NSGA-II for f1=x^2 and f2=(x-2)^2, x in\[0,2\]. Every point in this interval is Pareto optimal. Reported objective pairs are an approximation to that continuum; there is no single preferred compromise.

`pentarnion_and_log.p` searches five real Pentarnion coefficients for the known target1+i, and demonstrates positive logarithmic coordinates with target100. All bodies execute cached native callbacks; no interpreted solver fallback.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
