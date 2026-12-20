# Heat across a plate

Hold the left edge at 350 K and the right at 300 K. The top and bottom are insulated. The horizontal midline passes through 325 K at the centre.

## Run the model

Open [the project](project.pprj) in Pentarnion Studio. Select [the model](builder-heated-plate.p) and choose **Run File**. Check the values in the Command Window and compare the two panels.

## Try it in Model Builder

Change the value of `hot` from 350 to 380. Expect 340 K at the centre and a steeper slope. Set it to 300 to see a flat profile. Apply the change and choose **Solve**. To run the edited script separately, choose **Send to Editor** and then **Run File**.

## Numerical check

Every midline probe must agree with the linear solution to within 0.000001 K. The net heat supply must also vanish to within 0.000001 W.
