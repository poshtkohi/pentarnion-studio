# Native state dependent and singular mass operators

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`state-dependent-decay.p`](state-dependent-decay.p) |
| [`singular-mass-constraint.p`](singular-mass-constraint.p) |

## Project notes

`state-dependent-decay.p` solves (1+y)y'=-(y+y^2), y(0)=1. Its exact answer is y(t)=exp(-t). Both RHS and mass callbacks compile to reusable native modules; the generated residual Jacobian includes the dM/dy\*y' term automatically.

`singular-mass-constraint.p` uses a singular mass matrix without inverting it. The second coordinate is algebraic, z=x^2, and IDAS solves the locally regular index-one system. The adapter reports this local contract explicitly and does not claim general higher-index reduction.

Run each .p directly or open `project.pprj`. See `specs/mass_operators_v0_2.txt`.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
