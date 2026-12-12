# Parallel Computing

Start with independent vector and matrix operations, then move on to parallel loops, background jobs, and ensembles of numerical models.

## Start here

| Project | What to try |
| --- | --- |
| [Parallel vectors](parallel-vectors/) | Begin with `real_vectors.p`, then use `per_call_threads.p` to experiment with the worker limit on an individual call. |
| [Parallel matrices](parallel-matrices/) | Run `main.p` to compare serial and parallel matrix products, inspect worker reports, and check batched products. |
| [Parallel programming and background jobs](parallel-programming/) | Try `disjoint-tiles.p` for indexed results, reductions, and scans. Then run `background-owner.p` to see how a background result is adopted. |
| [Native map ensembles](parallel-map-ensembles/) | Run independent map trajectories in parallel and check selected results against serial execution. |
| [Pentarnion coefficient search](parallel-pentarnion-coefficient-search/) | Start with `analytic-smoke.p` before running the full search or a resumable sweep. |
| [Search across six ordered ODEs](parallel-six-word-ode-search/) | Run `search.p` to explore parameter choices for six vector fields with distinct multiplication orders. |
| [Structured parallel research](structured-parallel-research/) | Explore bounded pipelines and shared candidate selection, then try an ODE ensemble or concurrent parameter fits. |

Open the `.pprj` and choose **Run File** for the selected script. Begin with the vector or loop examples to inspect the results before starting a parameter search.

[All example categories](../README.md)
