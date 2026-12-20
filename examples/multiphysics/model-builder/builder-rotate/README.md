# Rotate a solid

A strip measuring 3 m × 1 m × 0.6 m lies in a uniform electric field. Its surface potential is 5x volts, where x is the laboratory coordinate in metres. Does the voltage span change when you turn the strip?

## Turn the strip by a quarter turn

1. Open [project.pprj](project.pprj), select [builder-rotate.p](builder-rotate.p) and choose **Modelling → Open from Editor**.
2. Choose **Run Checks**. Read the projected length and potential span in **Study log**.
3. Return to **Geometry**, select `strip` and choose **Rotate**. Set **Snap** to **15°** and drag the blue Z ring through six steps in a single turn. Both directions produce the same span.
4. Inspect **Generated script**. The angle in `cadrotate` is in radians. The original length parameter `span` still determines the long edge.
5. Choose **Run Checks** again. Use **Undo** and **Redo** to compare orientations. Recalculate after each edit to update **Results**.

## Check the potential span

The prescribed surface potential also solves Laplace's equation inside the strip. The difference between its largest and smallest values is five times the strip's projected length along X.

| Orientation | Length along X | Potential span |
| --- | --- | --- |
| Long edge parallel to X | 3 m | 15 V |
| Long edge parallel to Y | 1 m | 5 V |

The script compares the numerical voltage span with the prediction from `strip.bounds`. It also checks that the volume stays at 1.8 m³. The exact linear profile holds for intermediate angles and rotations about the other axes too.
