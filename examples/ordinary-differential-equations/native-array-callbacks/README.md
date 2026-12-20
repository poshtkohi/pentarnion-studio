# Native array callbacks and matrix ODE states

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`matrix-product-derivatives.p`](matrix-product-derivatives.p) | Evaluate a coordinate Jacobian with `jacobian`. |
| [`quaternion-array-ode.p`](quaternion-array-ode.p) | Solve an ordinary differential equation with `odesolve`. |

## Project notes

`matrix-product-derivatives.p` shows a true 2x2 matrix function compiled once to a cached shared DLL/SO, and checks its complete real-coordinate Jacobian. `quaternion-array-ode.p` evolves two quaternion entries together and plots selected coordinates without dropping any of the four coefficients per entry.

Use matrix&lt;R,C&gt;, pentarnionmatrix&lt;R,C&gt;, or matrix&lt;A,R,C&gt; for explicit native shape contracts. Ordinary matrix declarations remain resizable. Native arrays cross the C ABI in row-major cell order then algebra coefficient order; source linear indexing remains MATLAB column-major and one-based. Derivatives are ordinary real-coordinate derivatives of all retained coefficients.

See `specs/native_arrays_v0_2.txt` for supported operations and resource bounds.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
