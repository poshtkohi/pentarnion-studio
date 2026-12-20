# Interactive graphs and reproducible layouts

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Plot a graph using its nodes and edges with `plotgraph`. |
| [`multigraph_positions.p`](multigraph_positions.p) | Plot a graph using its nodes and edges with `plotgraph`. |
| [`reproducible_saved_layout.p`](reproducible_saved_layout.p) | Plot a graph using its nodes and edges with `plotgraph`. |

## Project notes

- `main.p` — directed weighted shortest path, stable node/edge identities, labels, arrowheads and highlighted physical edges. Ctrl-click adds/removes selection; Escape or the context menu clears graph selection. The Move node toolbar tool drags a node in the current orthographic camera plane; Rotate remains separate. Data cursor tips report node ID/label/coordinates or edge ID/endpoints/real weight.

- `multigraph_positions.p` — parallel physical edges, reverse directions and a self loop, plus a three dimensional sphere layout. Edge IDs are input row numbers; choosing highlight\_edges is unambiguous for a multigraph. The path option alone chooses the lowest matching physical edge ID at each consecutive node pair.

- `reproducible_saved_layout.p` — seeded random coordinates, schema1 JSON positions, selection/highlight metadata and strict topology/weight/label matching on restore. Running it writes `interactive_graph_layout.json` beside the project data files. Its explicit overwrite=1 only replaces that generated example artifact.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
