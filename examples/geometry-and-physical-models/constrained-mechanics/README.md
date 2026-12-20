# Native holonomic constrained mechanics

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`rattle-circle-invariants.p`](rattle-circle-invariants.p) | Constant-mass separable mechanics with compiler-generated constraint jets. |
| [`gravitational-pendulum.p`](gravitational-pendulum.p) | A pendulum in Cartesian coordinates, with no hand-written multipliers/Jacobian. |
| [`five-coordinate-constrained-motion.p`](five-coordinate-constrained-motion.p) | Five coefficient coordinates are explicitly interpreted as real configuration. |

## Project notes

constrainedmechanics(@potential,@constraints,q0,v0\[,options\]) is an explicit real-coordinate separable mechanics interface: H(q,p)=1/2 p^T M^-1 p+V(q),  g(q)=0, M q''=-grad(V)-G(q)^T lambda,  G=dg/dq. It supports1..16 real configuration coordinates,1..n independent autonomous real constraints, and a constant real symmetric positive-definite mass. Mass may be a scalar, diagonal vector or full n-by-n matrix.

Potential returns one explicitly real scalar; constraints returns a real scalar or tuple. Both begin with one complete q-coordinate group, followed by fixed parameters bound through parameters and constraint\_parameters options. Configuration groups may consist of real/Pentarnion scalar parameters, but all physical configuration coordinates are explicitly flattened real values. A Pentarnion initial value supplies its five ordered coefficients; no automatic mechanical meaning, mass, metric or energy identity is inferred.

The compiler generates the potential gradient, constraint Jacobian and constraint Hessians in cached native shared libraries. Changing initial data, mass, integrator controls or trailing parameter values reuses those bodies. Parentheses in any ordered algebra expressions retain their usual semantics.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
