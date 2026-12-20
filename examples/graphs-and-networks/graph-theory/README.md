# Graph paths, networks and Laplacians

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Work with the Laplacian of a graph with `graphlaplacian`. |
| [`coupled-pentarnion-network.p`](coupled-pentarnion-network.p) | Work with the Laplacian of a graph with `graphlaplacian`. |

## Project notes

Open `project.pprj` and run `main.p` to inspect real weighted undirected/directed graphs, shortest paths, spanning forests, connected components, centrality, Laplacians, adjacency matrices, topological ordering and cycle witnesses. Node IDs are one-based. An edge row is \[source,target\]. Original edge IDs are the input row numbers. options(n=...) retains isolated nodes.

Run `coupled-pentarnion-network.p` for a three-node path diffusion experiment. Its explicitly declared native ODE preserves all five coefficients, uses a compiler-generated analytic Jacobian and conserves the network mean. The graph Laplacian is shown alongside the equation. This example does not imply a generic graph-to-ODE compiler; its three node equations are written explicitly.

Real weights are path costs. The automatic shortest-path method chooses Dijkstra for nonnegative weights and Bellman-Ford if any edge is negative. Reachable negative cycles have status="negative\_cycle" and no distance. Unreachable paths have status="unreachable". Check distance\_available before using the distance field; a missing distance is represented by0 with that flag off, never by infinity. Bellman-Ford conservatively reports any negative cycle reachable from the source, including one not leading to the chosen target.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
