# Root finding and Pentarnion equilibria

Solve for a root of a supplied function with `rootsolve`.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

It prints solver reports and opens two subplots. Native callbacks compile before solving; later changes to brackets, guesses, tolerances and fixed parameter values reuse their structural cache. tic/toc excludes compilation. penta-run intentionally disables figures, so use Studio for the complete example.

Expected principal results:

```text
scalar root with a=2: sqrt(2), about1.414213562373095
changed a=3: sqrt(3), about1.732050807568877
system root: [1,1]
both ordered Pentarnion equations recover target1+i-j+0.25*ell
map fixed point:2+2*j
autonomous driven-decay equilibrium:3
no_real_root has converged=0, residual_norm>=1; it is not a root
```

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
