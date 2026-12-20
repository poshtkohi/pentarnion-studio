# Paper spin geometry, alternating form and native dynamics

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`distinguished-space-and-energy.p`](distinguished-space-and-energy.p) | Evaluate geometric quantities in a coordinate chart with `chartgeometry`. |
| [`fixed-gamma-spin-dynamics.p`](fixed-gamma-spin-dynamics.p) | Solve an ordinary differential equation with `odesolve`. |

## Project notes

These scripts reproduce explicit definitions from the supplied AlgebraGeomSpinModel.tex. They use the Studio normalized A\_gamma\_v1 basis. The fixed workspace gamma=1 matches the numerical algebra\_gamma parameter. Changing gamma requires changing both; multiplication is immutable within a run.

`distinguished-space-and-energy.p` constructs the paper's h\_gamma/b/c frame and normal, checks the six-product multiplication energy against its closed formula, represents the real alternating three-form in (a,b,c,ell) coordinates and verifies its oriented Hodge dual. The sphere embedding retains all five real coefficients. The induced Euclidean Gaussian curvature is1: algebra-induced energy anisotropy does not turn a rigidly tilted sphere into a different intrinsic geometry.

`fixed-gamma-spin-dynamics.p` directly compiles the paper's three real Lie-Poisson equations and automatic Jacobian. The bracket is the ordinary real cross product in the orthonormal adapted basis, with the paper's stated sign. The script checks sampled spin-length and Hamiltonian errors. Numerical preservation is tolerance- dependent; the autonomous unit-sphere model is not presented as a chaotic example. Momentum/velocity/canonical Hamiltonian mechanics are not silently substituted.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
