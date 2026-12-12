# Parallel native ODE and PDE refits

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`ode-multistart-profile-and-bootstrap.p`](ode-multistart-profile-and-bootstrap.p) |
| [`pde-parameter-refits-at-an-observed-node.p`](pde-parameter-refits-at-an-observed-node.p) |

## Project notes

`ode-multistart-profile-and-bootstrap.p` demonstrates independent ODE parameter fits, nuisance-profile infrastructure and residual-bootstrap fitted-mean bands. `pde-parameter-refits-at-an-observed-node.p` fits a real FD reaction-diffusion model at one selected node. The known uniform field gives an independent exponential reference. Its Jacobians are explicitly finite differences of native PDE solves.

Both reuse the existing penta\_inference DLL/Ceres scheduler and Studio's shared CPU budget. ODE equations/reaction callbacks compile to cached native DLLs/SOs; each fit owns native solver buffers. No interpreted scientific model runs inside the fitting loop. Outer workers use inner\_threads=1. Scalar observation lookups reuse a cached complete trajectory/Jacobian at each physical parameter vector.

Pass complete fixed initials/parameters in options and select fit\_parameters (names/indices) plus optional fit\_initial coordinates. theta0/starts contain the selected physical fit coordinates. Select observation\_coordinates explicitly for subsets of an ODE state or PDE field. Native solver output times must actually exist; no sample interpolation is substituted for PDE observations.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
