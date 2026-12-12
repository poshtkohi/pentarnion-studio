# Native implicit DAEs and hybrid event resets

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`index_one_constraint.p`](index_one_constraint.p) | Solve a differential-algebraic system with `daesolve`. |
| [`state_dependent_mass.p`](state_dependent_mass.p) | A state-dependent mass enters naturally through an implicit residual. |
| [`hybrid_bounce.p`](hybrid_bounce.p) | Continuous root localization followed by a cached native reset and IDAS restart. |
| [`pentarnion_implicit_decay.p`](pentarnion_implicit_decay.p) | One Pentarnion residual supplies five real equations and generated derivatives. |

## Project notes

Native implicit residual DAEs and localized hybrid events (roadmap8 initial stage)

Examples: `index_one_constraint.p`, `state_dependent_mass.p`, `hybrid_bounce.p`, `pentarnion_implicit_decay.p`. The optional Qt-free penta\_dae module uses pinned SUNDIALS7.9.0 IDAS with variable-order BDF and a dense linear solver. The local idas-sdk adds static IDAS; it does not change the original CVODES/ARKODE SDK or any global MSYS2 configuration. `tools/bootstrap-idas.ps1` and `third-party/idas-dependencies.lock.json` pin source/hash/flags/BSD notices.

Syntax: daesolve(residual,y0,yp0,options(algebraic=mask,...)). A residual begins (real time, complete y parameters, complete yp parameters\[,fixed parameters\]) and returns n residual coordinates F(t,y,yp)=0. Both groups may comprise real and Pentarnion scalars but may not split one Pentarnion across the y/yp boundary. A Pentarnion contributes every coefficient in (1,i,j,k,ell) order. Initial data may be scalars or vectors, including Pentarnions; records return real coordinate columns. Nothing projects or silently discards a coefficient. n is bounded to32. parameters binds trailing fixed residual arguments. Residual/event/reset bodies are cached native callbacks, not interpreter AST calls inside solver steps. Changing runtime parameters/initials/solver settings reuses an unchanged body.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
