# Dimensions, Affine Units And Algebra-Valued Quantities

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`conversions-and-dimensional-checks.p`](conversions-and-dimensional-checks.p) | Units remain explicit. unitvalues is the deliberate stripping operation. |
| [`force-energy-and-array-units.p`](force-energy-and-array-units.p) | Explicit elementwise quantity arithmetic for real scalar/array magnitudes. |
| [`rational-dimensions-and-real-roots.p`](rational-dimensions-and-real-roots.p) | — |
| [`absolute-temperatures-and-log-levels.p`](absolute-temperatures-and-log-levels.p) | Convert values between physical units with `unitconvert`. |
| [`whole-quaternion-physical-quantities.p`](whole-quaternion-physical-quantities.p) | Convert values between physical units with `unitconvert`. |

## Project notes

`conversions-and-dimensional-checks.p` and `force-energy-and-array-units.p` preserve the original real integer-dimension API. `rational-dimensions-and-real-roots.p` demonstrates exact rational SI dimensions and odd/even real root branches. `absolute-temperatures-and-log-levels.p` uses explicit absolute/delta temperatures, dBm/dBV levels and linear reference conversions. `whole-quaternion-physical-quantities.p` retains typed quaternion coefficients through conversion, ordered products and equation division.

quantity records are explicit. unitvalues extracts magnitudes deliberately; ordinary arithmetic and native AD do not strip units. Products on quantity arrays are entrywise. Nonlinear absolute/logarithmic units require real values. Integer whole-algebra powers preserve ordered multiplication; fractional algebra roots reject. Distinct algebra definitions cannot mix. K\_abs is absolute Kelvin; K/delta\_K are linear Kelvin deltas. Log levels must convert to linear values before addition/products. All units remain opt-in.

The lazy native units DLL shares Studio's CPU thread budget for real array work. See `specs/physical_quantities_v0_2.txt` for bounds and precise semantics, and `specs/equation_units_v0_2.txt` for independent equation-level SI checks.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
