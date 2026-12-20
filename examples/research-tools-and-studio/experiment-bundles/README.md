# Safe data-only experiment bundles

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`snapshot-real-analysis.p`](snapshot-real-analysis.p) | Capture scientific data and the exact current source as data-only JSON. |
| [`snapshot-imported-pentarnion-calculation.p`](snapshot-imported-pentarnion-calculation.p) | — |

## Project notes

Run `snapshot-real-analysis.p` or `snapshot-imported-pentarnion-calculation.p`. Each intentionally overwrites only its named demonstration `.pexp.json` file via options(overwrite=1), allowing the example to run again. The second also writes `selected-samples.csv`. The default saveexperiment behavior refuses an existing filename. Exports are bounded atomic JSON publications, not executable archives.

saveexperiment(path,typed\_record\[,options(name=...,settings=options(...), artifacts=options(label="project-relative-file",...),overwrite=0)\]) captures:

- The full typed numerical/research record and optional scientific settings.
- Exact current invocation bytes plus all recursive analyzed import snapshots, encoded as base64 with byte lengths and SHA-256 identities.
- Current framework scientific provenance/native callback keys/backend identity.
- Separately captured execution paths, compilation/scheduling metadata and time.
- Optional explicitly selected external artifact filenames, byte sizes and hashes.

## Supporting files

- [`quadratic-model.p`](quadratic-model.p) · Supporting script

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
