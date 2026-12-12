# Native Ordered Algebra Network Dynamics

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`real_network_diffusion.p`](real_network_diffusion.p) | Solve a network dynamics model with `networksolve`. |
| [`pentarnion_network_diffusion.p`](pentarnion_network_diffusion.p) | Solve a network dynamics model with `networksolve`. |
| [`local_oscillator_network.p`](local_oscillator_network.p) | Solve a network dynamics model with `networksolve`. |
| [`stiff_network_bdf.p`](stiff_network_bdf.p) | Solve a network dynamics model with `networksolve`. |

## Project notes

networksolve(local\_ode,G,initial,options(...)) evaluates one cached native ODE kernel for all nodes. Rows of initial identify stable nodes; each row contains all local real coordinates, or the matching Pentarnion matrix entries. Mixed real/Pentarnion ODEs can use a flat real row containing the full typed coordinates. state\_names/state\_widths describe the exact declaration order. The same native structural key is used by ordinary odesolve: changing node count, topology, real weights, parameters, gamma, initial data or solver settings does not rebuild an unchanged node body. Generated local Jacobians are available in that binary.

method="rk4" uses explicit fixed-step RK4, with step as the maximum actual step and exact stored sample times. Its Jacobian report says compiled\_not\_used\_rk4; refine step and compare results for nonlinear experiments. rtol/atol are rejected for RK4 rather than silently ignored.

method="bdf" uses adaptive CVODES BDF, with rtol/atol and an optional maximum step (step=0 lets the integrator choose). Stored samples come from the native solver interpolant. Generated local Jacobians and incoming CSR graph coupling produce matrix-free Jacobian-vector products. Local block-Jacobi LU preconditions SPGMR; no global dense Jacobian is assembled. krylov\_dimension controls bounded Krylov storage. Statistics report actual accepted steps, largest/last step, local Jacobian evaluations, J\*v calls, block factorizations and solver iterations/failures.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
