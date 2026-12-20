# Local refinement around a cooling hole

Subtract a disk from a unit square. The solid generates 1,000 W per cubic metre. The bore and outside edges stay at 300 K. A horizontal cut below the bore shows the effect of cooling.

## Run the model

Open [the project](project.pprj) in Pentarnion Studio. Select [the model](builder-perforated-plate.p) and choose **Run File**. Check the values in the Command Window and compare the two panels.

## Try it in Model Builder

Change `radius` from 0.15 to 0.20. Keep it below 0.25 so the probe line stays in the solid. Inspect the change in heat removal. Then halve the last entry in `refine_box` to improve the local resolution. Apply the change and choose **Solve**. To run the edited script separately, choose **Send to Editor** and then **Run File**.

## Numerical check

The CAD area uses the exact disk area. Heat removal uses the area of the triangular mesh times the 0.02 m thickness. These two areas differ because straight edges approximate the circle.
