# Pentarnion Gravity - Continuous Trails

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`TwoBody.p`](TwoBody.p) | The optional diagnostics compare the same initial conditions in the Newtonian limit. |
| [`ThreeBody.p`](ThreeBody.p) | The optional diagnostics compare the same initial conditions in the Newtonian limit. |

## Project notes

Open `project.pprj` in desktop Studio with Interactive Controls and Animation enabled. Open `TwoBody.p` or `ThreeBody.p` and press F5. Studio integrates the Pentarnion model and its Newtonian comparison, then starts one seekable movie. The current markers and bright recent trails use each body's colour. Pale strokes mark older positions, and the neutral paths show the Newtonian reference.

finishTime sets the integration horizon in model-time units. sampleInterval sets the spacing of saved ODE samples. playbackSeconds and movieFps control display time and frame count. trailTime sets the recent trail length in model time. The default 500-second movie contains 6,000 frames at 12 fps. The last frame starts at 499.9167 seconds and shows the final saved model positions.

To replay at a different speed, set Playback length (seconds) in the figure's Trajectory playback panel and click Open movie at this duration. A 50-second movie at 12 fps uses the same solved samples and shows 600 frames. Enable showDiagnostics to display the four-panel comparison alongside the movie.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
