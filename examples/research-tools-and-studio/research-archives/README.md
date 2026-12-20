# Research Archives

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`capture-fit-and-query-catalogue.p`](capture-fit-and-query-catalogue.p) | Minimize a supplied objective function with `minimize`. |
| [`migrate-version-one-bundle.p`](migrate-version-one-bundle.p) | — |
| [`replay-captured-random-and-native-model.p`](replay-captured-random-and-native-model.p) | Save an experiment archive with `savearchive`. |

## Project notes

Research archive examples (extension17)

`capture-fit-and-query-catalogue.p` records a native fit with automatic call metadata, loads its typed data, and filters verified experiments by family and scalar cost.

`replay-captured-random-and-native-model.p` captures source/RNG history and explicitly replays it in an isolated fresh session/output directory. Loading/cataloguing is data-only. Current-prefix capture excludes the save/replay suffix of this script.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
