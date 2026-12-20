# Native Evolution Sessions

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`checkpoint-islands-and-resume.p`](checkpoint-islands-and-resume.p) | Native objective plus deterministic complete-generation resume across workers. |
| [`constrained-integer-basins-and-verification.p`](constrained-integer-basins-and-verification.p) | Evolve a discrete-time model with `evolve`. |
| [`multiple-native-local-basins.p`](multiple-native-local-basins.p) | Evolve a discrete-time model with `evolve`. |

## Project notes

Native evolutionary session examples (extension18)

`checkpoint-islands-and-resume.p` explicitly overwrites its demonstration checkpoint for the first stage, pauses at generation8, then resumes retained CMA adaptation with a different shared thread limit. Later uninterrupted continuation of an existing scientific study should use resume=1 without overwriting that study.

`constrained-integer-basins-and-verification.p` has independently calculable optimum (2,-1.5), objective0.25 under integer x and x+y&lt;=0.5. Integer coordinates stay fixed within each continuous local basin. A separate compiled verification objective adds a known0.01 offset; its score remains separate from the search score.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
