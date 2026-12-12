# Higher Index Descriptor Systems

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`index-three-consistent-initial-sensitivities.p`](index-three-consistent-initial-sensitivities.p) | Solve a linear differential-algebraic system with `lineardaesolve`. |
| [`index-two-hidden-constraint.p`](index-two-hidden-constraint.p) | Solve a linear differential-algebraic system with `lineardaesolve`. |
| [`local-residual-rank-diagnostics.p`](local-residual-rank-diagnostics.p) | — |

## Project notes

Bounded higher-index descriptor examples (extension10)

`index-two-hidden-constraint.p` includes an independent finite decay plus a nilpotent algebraic chain, with exact manufactured x=omega\*cos and z=sin.

`index-three-consistent-initial-sensitivities.p` reconstructs two hidden derivatives using compiled time jets through AD3. Parameter probes repeat the complete native consistency projection and solve; the initial y0/yp0 Jacobians are explicitly finite-difference results, not an unavailable analytic mixed fourth derivative.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
