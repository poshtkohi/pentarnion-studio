# Parallel matrix operations

Multiply matrices and inspect the numerical result with `matmul`.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

Open `project.pprj` in Studio and Run `main.p`, or use penta-run `main.p`. The script uses a fixed random seed, compares one/four-thread native products, prints wall times and actual host workers, and restores automatic threads. It warms the module/persistent workers before timing. Timings vary; this is a warm end-to-end script illustration, not a promised speedup. A cold, very short product can finish on the driver before newly created workers have awakened.

Expected assertions/results:

- Serial and parallel products agree within1e-10 Frobenius norm.
- A per-call threads override leaves threads()==4 unchanged.
- A row times a column gives the1x1 matrix \[32\].
- Batch products return A and2\*A; column sums \[5,7,9\], row means \[2;5\].
- The two explicitly parenthesized Pentarnion triple products differ.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
