# Parallel vector operations

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`real_vectors.p`](real_vectors.p) |
| [`pentarnion_vectors.p`](pentarnion_vectors.p) |
| [`per_call_threads.p`](per_call_threads.p) |

## Project notes

Open `project.pprj` in Studio, open either source tab, then Run File/F5. The scripts can also be run separately with penta-run from the Release bin. No files are written by these scripts. Save before Run uses the normal Studio workflow. The original first-paper project is independent of these examples.

`real_vectors.p` Requests four CPU threads, evaluates a large sine vector, computes ordered AXPY, real dot product and Euclidean norm, then demonstrates that a three-entry addition remains serial. parallel\_info records requested/effective counts, workers actually participating, peak concurrent workers, dispatch counts, last element count, threshold and whether the optional module is loaded. The AXPY last value is approximately 2.8414709848079; the small vector is \[5, 7, 9\]. Timing and exact worker participation depend on the CPU/run and are deliberately not asserted as fixed benchmark results.

`pentarnion_vectors.p` Uses five-component entry kernels, shows p\*q differs from q\*p, and verifies the vector sine agrees with the published whole-element scalar sine. Expected first products are computed directly by the scalar algebra in the assertions; operands and parentheses are preserved by the vector backend.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
