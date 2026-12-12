# Ordinary Differential Equations

Solve initial-value and boundary-value problems in Studio. Begin with a single Pentarnion decay equation, then compare time integrators, transform equations into new coordinates or work at higher precision.

## Start here

| Example | What to try |
| --- | --- |
| [Pentarnion decay](ode-decay/) | Run `main.p` to solve a Pentarnion decay equation with BDF and an analytic Jacobian. The Command Window displays the sampled solution. |
| [Compare ODE methods](ode-methods/) | Compare explicit Dormand–Prince and implicit ESDIRK on the same equation, initial state and sample times. |
| [Symbolic coordinate changes](symbolic-coordinate-odes/) | Rewrite a Pentarnion equation in hyperspherical or split-polar coordinates, then try a time-dependent affine chart. |
| [Adaptive boundary-value collocation](adaptive-boundary-collocation/) | Check an analytic solution, inspect mesh refinement and resolve two solution branches of the Bratu problem. |
| [Stiff multiprecision integration](multiprecision-stiff-radau/) | Integrate a system with fast and slow states using multiprecision Radau IIA and inspect its error estimate. |
| [Multiprecision sensitivities](precision-ode-parameter-sensitivity/) | Differentiate a constant-mass flow with respect to its forcing and rate, then compare with known derivatives. |

Open the example's `project.pprj` in Studio, select a script and choose **Run File**. Check the project's README for solver or module requirements where supplied.

[All example categories](../README.md)
