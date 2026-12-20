# Implicit diffusion with FD and P1 finite elements

This dt exceeds the explicit RK4 diffusion limit on this grid.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open [`implicit_diffusion.p`](implicit_diffusion.p) and choose **Run File** (F5).

## Project notes

pdesolve(...,options(integrator="imex\_euler")) applies explicit local reaction and implicit linear diffusion using FD or P1 FE consistent mass. This is a first-order IMEX method: reduce time\_step to improve accuracy. It removes the diffusion CFL restriction, but does not remove an explicit stiff-reaction restriction. One sparse factorization is reused while the actual time step is unchanged and across coefficients; sparse factorization/solves remain serial. RK4 is still the default, and retains its original explicit stability checks. This is not BDF, fully implicit nonlinear reaction solving, or an adaptive integrator.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
