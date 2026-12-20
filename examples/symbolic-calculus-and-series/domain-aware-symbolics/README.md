# Symbolic domains, variable gamma and matrix equations

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`variable-gamma-and-associators.p`](variable-gamma-and-associators.p) |
| [`assumptions-functions-and-complex-roots.p`](assumptions-functions-and-complex-roots.p) |
| [`conditional-symbolic-matrix-equations.p`](conditional-symbolic-matrix-equations.p) |

## Project notes

`variable-gamma-and-associators.p` expands the actual five-dimensional table with symbolic gamma, differentiates its normalization/mixing coefficients, and preserves nonassociative bracketing. Specialization produces checked fixed-context native source for the existing shared-library cache.

`assumptions-functions-and-complex-roots.p` shows explicit positive/nonzero domains, product/quotient/chain rules, declared formal functions and principal complex radicals. Numeric conversion rechecks all domain assumptions.

`conditional-symbolic-matrix-equations.p` solves a central symbolic matrix equation and prints its nonzero pivot conditions. These conditions are part of the result, not an unconditional uniqueness claim. The emitted source retains runtime guards and uses the same typed native compiler as ODEs.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
