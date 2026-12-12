# Native objective optimization

Minimize a supplied objective function with `minimize`.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

All objectives and constraints are compiled native functions, with generated gradients when a selected algorithm requests them. Native finite\_difference is explicit; no interpreted fallback.

Expected examples:

- LBFGS solves Rosenbrock from\[-1.2,1\] to approximately\[1,1\].
- SLSQP minimizes a quadratic with g(x)=x+y-1&lt;=0 and h(x)=x-y=0 at\[0.5,0.5\].
- CRS2-LM, bounds\[-1,1\],seed42 finds a candidate near0.25. A finite global search is not a certificate of the global minimum; its termination budget is reported.
- Subplots retain objective and constraint-violation histories.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
