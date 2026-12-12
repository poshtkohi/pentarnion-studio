# Native algebras and custom multiplication tables

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`quaternion-rotations-and-products.p`](quaternion-rotations-and-products.p) | — |
| [`complex-and-real-algebras.p`](complex-and-real-algebras.p) | — |
| [`octonion-bracketing.p`](octonion-bracketing.p) | Evaluate how changing the grouping affects a three-factor product with `associator`. |
| [`sedenion-zero-divisors.p`](sedenion-zero-divisors.p) | — |
| [`dual-numbers-and-rigid-motion.p`](dual-numbers-and-rigid-motion.p) | — |
| [`clifford-and-split-algebras.p`](clifford-and-split-algebras.p) | — |
| [`associative-lie-and-jordan-presets.p`](associative-lie-and-jordan-presets.p) | Evaluate how changing the grouping affects a three-factor product with `associator`. |
| [`import-custom-multiplication-table.p`](import-custom-multiplication-table.p) | Work with an imported algebra multiplication table with `import_algebra`. |
| [`native-quaternion-jacobians-and-odes.p`](native-quaternion-jacobians-and-odes.p) | Evaluate a coordinate Jacobian with `jacobian`. |
| [`import-csv-and-excel-products.p`](import-csv-and-excel-products.p) | Work with an imported algebra multiplication table with `import_algebra`. |
| [`prepare-csv-xlsx-tables.p`](prepare-csv-xlsx-tables.p) | — |
| [`whole-element-calculus.p`](whole-element-calculus.p) | Work with an imported algebra multiplication table with `import_algebra`. |
| [`algebra-vector-projections.p`](algebra-vector-projections.p) | — |
| [`quaternion-roots-maps-and-fitting.p`](quaternion-roots-maps-and-fitting.p) | Solve for a root of a supplied function with `rootsolve`. |

## Project notes

The quaternion rotation script also draws a 3D trajectory. The other scripts print calculations and check mathematical identities with assert.

```text
algebra H = builtin_algebra("quaternion");
element<H> q = 1 + 2*H.i - H.j;
element r = element(H,[1,2,-1,0]);
element s = element(H,1,2,-1,0);
algebra A = import_algebra("dual-numbers.json");
```

Builtins: real, complex, quaternion, octonion, sedenion, dual, dual\_quaternion, split\_complex, split\_quaternion, clifford, matrix2, lie\_so3 and jordan\_sym2. Clifford signatures use literal options(p=positive,q=negative); at most six generators (64 real coefficients). Other native families have fixed dimensions. All elements carry an immutable definition, so similarly named bases in different algebras do not mix implicitly. Existing Pentarnion i/j/k/ell and the existing complex(...) type retain their original meanings.

## Supporting files

- [`dual-numbers.json`](dual-numbers.json) · Data or settings
- [`dual-products-metadata.json`](dual-products-metadata.json) · Data or settings
- [`dual-products.csv`](dual-products.csv) · Data table
- [`matrix-two-by-two.json`](matrix-two-by-two.json) · Data or settings
- [`dual-products.xlsx`](dual-products.xlsx) · Spreadsheet

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
