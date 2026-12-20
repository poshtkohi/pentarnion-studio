# Batched complex solves and pivoted factorizations

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`complex-solves-and-pivoted-factors.p`](complex-solves-and-pivoted-factors.p) |
| [`independent-matrix-pages.p`](independent-matrix-pages.p) |

## Project notes

`complex-solves-and-pivoted-factors.p` checks a complex matrix solve against a known answer, verifies a checked inverse and reconstructs P\*A\*Q=L\*U.

`independent-matrix-pages.p` uses rank3 records for separate experiments, including singleton batch expansion, shared CPU thread budgeting and per-page inverses.

The existing penta\_nd DLL/SO provides all operations. A scaled FullPivLU per page supplies factors, rank and conditioning; an unnecessary SVD is avoided. Solve/inverse failures are explicit for singular/unreliable matrices. Physical axis metadata and complete complex coordinates are retained. Inner Eigen parallelism is disabled so independent pages respect Studio's CPU pool.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
