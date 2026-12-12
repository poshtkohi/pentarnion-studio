# Named fields, native maps and complex FFTs

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`complex-fft-and-shapes.p`](complex-fft-and-shapes.p) | Compute a multidimensional Fourier transform with `ndfft`. |
| [`native-field-map.p`](native-field-map.p) | — |
| [`pentarnion-components.p`](pentarnion-components.p) | Compute a multidimensional Fourier transform with `ndfft`. |

## Project notes

The three scripts demonstrate arbitrary-length complex FFTs, column-major shape/index rules, immutable updates, singleton expansion, named coordinates, native cached scalar maps, interpolation and Pentarnion component plots.

Constructors:

```text
ndarray(real_values,shape[,options])
complexarray(real_values,imag_values,shape[,options])
pentarray(Pentarnion_values,shape[,options])
```

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
