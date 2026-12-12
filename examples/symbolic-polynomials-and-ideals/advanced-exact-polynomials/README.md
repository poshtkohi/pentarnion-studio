# Exact polynomials, root isolation and first integrals

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

For a worksheet, open its `.pw` file and choose **Run All**.

## Included examples

| Script | Worksheet | What it demonstrates |
| --- | --- | --- |
| [`native-exact-symbolics.p`](native-exact-symbolics.p) | [`native-exact-symbolics.pw`](native-exact-symbolics.pw) | Exact polynomials, roots and first integrals. |
| [`exact-determinants-and-balls.p`](exact-determinants-and-balls.p) | [`exact-determinants-and-balls.pw`](exact-determinants-and-balls.pw) | This worksheet accepts a completed computation in the FLINT-enabled profile or an explicit unavailable-provider report in the native-only profile. |

## Project notes

Run `native-exact-symbolics.p` or use Run All in `native-exact-symbolics.pw`. These examples use the optional native symbolic-workflow module. Root isolation and the exact rational operations run locally without the Python provider.

Polynomial operations use explicitly ordered indeterminates over Q. They reject approximation, implicit parameter fields and algebraic coefficients. Monomial orders are lex, grlex and grevlex. Elimination uses lex with eliminated indeterminates listed first. The algorithm returns generators of the elimination ideal. It leaves attainable projections and real feasibility to separate checks.

The ideal membership report contains exact quotients in original generator order in its structured data. The square-free decomposition returns factors and their multiplicities. Native Sturm intervals are rational, disjoint, and each encloses exactly one real algebraic root with its multiplicity. The precision option sets interval width and does not claim a numerical root value.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
