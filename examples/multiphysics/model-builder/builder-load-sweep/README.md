# Heat source sweep

One edge of a heated unit slab stays at 300 K. Thirteen solves increase the volumetric heat source from 1 to 24 W per cubic metre. The field is shown at the final load.

## Run the model

Open [the project](project.pprj) in Pentarnion Studio. Select [the model](builder-load-sweep.p) and choose **Run File**. Check the values in the Command Window and compare the two panels.

## Try it in Model Builder

Change `maximum_load` from 24 to 12. The peak temperature rise at the last point should halve from about 12 K to about 6 K. Disable continuation and check whether the temperatures change. Apply the change and choose **Solve**. To run the edited script separately, choose **Send to Editor** and then **Run File**.

## Numerical check

For a one metre conductor with unit conductivity the temperature rise is $Q(x-x^2/2)$. The script compares the peak with $Q/2$ and checks that the integrated generation equals $Q$ in the unit volume.
