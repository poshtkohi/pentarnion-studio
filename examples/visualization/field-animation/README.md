# Saved PDE field playback and bounded native frame export

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`heat_field_playback.p`](heat_field_playback.p) | Native 2D heat solve followed by playback of immutable saved samples. |
| [`pentarnion_field_playback.p`](pentarnion_field_playback.p) | Every sample retains all five coefficients; the coefficient box inspects them. |
| [`export_selected_frames.p`](export_selected_frames.p) | Solve a partial differential equation with `pdesolve`. |
| [`export_native_video.p`](export_native_video.p) | Solve a partial differential equation with `pdesolve`. |

## Project notes

`heat_field_playback.p` solves a real 2D heat equation, then shows a surface player. `pentarnion_field_playback.p` displays an image player with all five original coefficients available in the plot's coefficient selector. Playback reads saved samples; no simulation/callback compilation runs on the GUI thread. Source data is immutable and bounded to eight million retained real coordinates per request and across open players. Each player uses at most 240 selected frames, at 1..60 frames per second. Nonuniform physical sample times are shown; playback FPS is a display rate, not an assertion of real-time physical integration.

animatefield(field,options(component=0,mode="surface",fps=15.0,loop=0)) supports native 1D/2D real/Pentarnion PDE result records. 1D fields display curves; 2D fields support mode="surface" or "image". Components are zero based, 0..4; a real field only accepts 0. Use first/last/stride/max\_frames to select original sample indices. Every selected coefficient uses one fixed range across the whole selection, preventing misleading per-frame color or vertical auto-rescaling. All original coefficients remain available; the component selector never substitutes norms.

The per-plot toolbar provides Play/Pause, Previous/Next, a frame slider, current time and coefficient selection. New players start paused. Language equivalents: animationframe(3); playanimation("on"); playanimation("off"). A custom title and mathematical labels survive frame changes; context text records time/component. Zoom/camera state remains stable during playback. Closing/replacing the plot stops its timer; replacing an animation clears its derived display bounds.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
