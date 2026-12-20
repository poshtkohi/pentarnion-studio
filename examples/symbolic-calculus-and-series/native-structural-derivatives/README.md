# Native Structural Derivatives

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`consistent-time-dependent-algebraic-constraint.p`](consistent-time-dependent-algebraic-constraint.p) | Native residual, analytic time/state derivatives, and no user Jacobian. |
| [`higher-index-structural-diagnostics.p`](higher-index-structural-diagnostics.p) | Solve a linear differential-algebraic system with `lineardaesolve`. |
| [`structural-sparsity-at-zero.p`](structural-sparsity-at-zero.p) | No derivative pattern is inferred from this numerical zero. |
| [`tensor-constrained-evolution.p`](tensor-constrained-evolution.p) | Solve a differential-algebraic system with `daesolve`. |
| [`tensor-native-derivatives-roots-and-fit.p`](tensor-native-derivatives-roots-and-fit.p) | Evaluate a coordinate Jacobian with `jacobian`. |

## Project notes

`structural-sparsity-at-zero.p` Shows native CSR Jacobian values at a zero of a derivative. The compiler retains the structural entry; changing inputs/parameters reuses the DLL/SO.

`consistent-time-dependent-algebraic-constraint.p` Diagnoses a nonlinear index-one residual, projects its initial conditions and computes full algebraic/differential initial derivatives including explicit time dependence. The result is passed directly to native IDAS daesolve.

`higher-index-structural-diagnostics.p` Shows conditional structural offsets of an index-three chain. It deliberately does not ask the local index-one initializer to reduce it. The independently validated constant-pencil lineardaesolve adapter solves this stated example.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
