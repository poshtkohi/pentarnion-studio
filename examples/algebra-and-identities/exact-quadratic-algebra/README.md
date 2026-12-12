# Exact quadratic-field algebra import

Exact import and independent symbolic comparison.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`exact-quadratic-algebra.p`](exact-quadratic-algebra.p) and choose **Run File** (F5).

## Project notes

Keep the two JSON tables in the same directory as the script. Both use the production import\_algebra entry point. The example needs native algebra and symbolic computing support in Studio and runs on a CPU.

Aster is a user name for the canonical gamma=1 table. The JSON uses coefficient\_domain="quadratic" and field={"radicand":2,"embedding":"positive\_real"}. Each pair \["a","b"\] denotes a+b\*sqrt(2) with rational a and b. The existing integer and rational-string spellings stand for b=0. JSON table indices are zero-based. Studio uses declared basis names and one-based array indexing.

Start by running the unedited tables. To see what the exact comparison does, make a copy of the whole folder and edit the coefficient of k in i\*j. This is the row with left=1 and right=2, and the term with output index 3. Change its pair \["0","1/2"\] to \["0","1/3"\]. The comparison lists the changed ordered basis pair and coordinate. The independent reference keeps the canonical normalization and never reads the supplied JSON.

## Supporting files

- [`aster-quadratic-table.json`](aster-quadratic-table.json) · Data or settings
- [`aster-sheared-quadratic-table.json`](aster-sheared-quadratic-table.json) · Data or settings

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
