# Parallel native map ensembles

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`main.p`](main.p) |
| [`checkpointed-independent-noise-streams.p`](checkpointed-independent-noise-streams.p) |

## Project notes

Run `main.p`. One row of the initial real-coordinate matrix is one independent task. Callbacks may return a real/Pentarnion scalar or typed tuple matching that row's state coordinates. Whole Pentarnion states occupy five adjacent real columns. The shared CPU budget controls outer workers and forces nested numerical work to one slot; threads is a maximum, and actual workers are reported separately.

Expected results: serial/parallel contraction outputs are exactly equal on this build/platform; the input zero fails reciprocal evaluation while rows1 and3 succeed; the logistic parameter remains unchanged in each corresponding row. The second plot shows one final sample for each parameter, not a full orbit or true branch continuation. Use mapdiagram for its existing sampled-orbit contract.

The native callback body is compiled once, with no interpreted per-evaluation fallback. New runtime fixed parameters or initial values reuse the same cache key. Each result retains row identities, completion counts, failure messages and separate escaped/success masks. Failed rows retain their last valid finite state.

## Supporting files

- [`map-runs.json`](map-runs.json) · Data or settings

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
