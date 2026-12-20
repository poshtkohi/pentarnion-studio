# Parallel real and Pentarnion PDE kernels

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`compare_serial_parallel.p`](compare_serial_parallel.p) | One PDE solve uses Studio's shared native CPU worker pool. |
| [`benchmark.p`](benchmark.p) | Solve a partial differential equation with `pdesolve`. |

## Project notes

Open `project.pprj` and run `compare_serial_parallel.p`. It compares identical native Pentarnion PDE bodies with threads=1 and threads=4, verifies every retained coefficient exactly, and prints timings and requested/granted/used workers. The default threads option inherits Studio's parallel settings; 0 means bounded automatic selection. Native callers may request a per-call cap; calls already inside the shared numerical worker pool remain serial to avoid oversubscription. Reaction and FD spatial work are parallel. Existing P1 FE assembly and independent component mass solves can use workers; factorization remains serial. Tiny problems may be slower with multiple workers.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
