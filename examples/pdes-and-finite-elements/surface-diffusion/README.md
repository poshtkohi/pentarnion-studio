# Consistent-mass surface heat and Pentarnion reactions

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`sphere-heat-eigenmode.p`](sphere-heat-eigenmode.p) | P1 triangular surface FEM, consistent mass, implicit diffusion. |
| [`pentarnion-surface-reaction.p`](pentarnion-surface-reaction.p) | Five state coefficients, ordered native reaction, real spatial diffusivity. |

## Project notes

surfaceheat(mesh,initial\[,options\]) solves on genuine2D P1 triangular surfaces embedded in2..5 real coordinates, with the induced Euclidean metric. It uses a consistent mass matrix (not mass lumping), backward Euler diffusion and IMEX Euler when a nonlinear reaction is supplied. Scalar diffusivity is real, finite, nonnegative and time-independent; it may be a compiled spatial field. Reaction is explicit: choose/validate a time step suited to its dynamics.

Initial data may be one real/Pentarnion value, one value per vertex, or a compiled function of every embedding coordinate returning real/Pentarnion. Explicit realN×5 initial coordinate matrices require options(width=5). The reaction signature is reaction(state,t,x1,...,xd\[,runtime parameters\]); the result has the same real/Pentarnion domain as state. Every initial, diffusion and reaction evaluation runs natively. Initial\_parameters, diffusion\_parameters and parameters respectively bind trailing function data. Changing those values or time controls reuses the cached shared code.

Default boundary condition is natural zero Neumann. Constant tagged Dirichlet data uses options(dirichlet=options(tag1=value,tag2=value,...)); initial data must already satisfy it and conflicting corner values are rejected. General time-dependent/Robin data and fully implicit nonlinear reactions are not part of this bounded first surface solver.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
