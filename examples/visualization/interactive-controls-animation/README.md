# Interactive controls and animation

Explore the effect of octonion multiplication order with interactive controls, then animate a radial wave and its centre-line section in a synchronized movie.

## Run in Studio

Open [project.pprj](project.pprj) in desktop Studio with **Interactive Controls and Animation** enabled. Run a standalone script or open its worksheet partner and choose **Run All**. Use `uicapabilities()` to check local support.

| Example | Script | Worksheet | What to try |
| --- | --- | --- | --- |
| Octonion controls | [Script](octonion-controls.p) | [Worksheet](octonion-controls.pw) | Change **Amplitude** and **Phase**, compare the bracketings with **Show other grouping**, then change **Samples** and apply it with **Run**. |
| Radial wave movie | [Script](wave-movie.p) | [Worksheet](wave-movie.pw) | Scrub through the 24 frames and compare the rotating surface with the section at $y=0$. |

Set `save_files` to `true` in the movie example to export an AVI and PNG frames at 960 × 540. Studio also writes an MP4 when an H.264 encoder is available. The export uses 12 frames per second for two seconds of playback.

[Visualization examples](../README.md)
