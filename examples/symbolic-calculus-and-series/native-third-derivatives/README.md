# Native analytic third directional derivatives

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`real-trilinear-derivative.p`](real-trilinear-derivative.p) | — |
| [`one-element-calculus-at-the-origin.p`](one-element-calculus-at-the-origin.p) | All five coefficients participate, including smooth pure-part limits at zero. |
| [`ordered-pentarnion-products.p`](ordered-pentarnion-products.p) | Differentiating independent argument blocks preserves both bracketings. |

## Project notes

Run any .p file from this project in Studio. Each example fits the default execution budget. The first request compiles a cached native DLL/SO through the existing checked scalar callback emitter; later unchanged bodies reuse it.

`real-trilinear-derivative.p` Mixed real polynomial/transcendental derivative and fixed runtime parameters.

`one-element-calculus-at-the-origin.p` Whole-Pentarnion exp/sin, including the smooth radial limit at a real element.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
