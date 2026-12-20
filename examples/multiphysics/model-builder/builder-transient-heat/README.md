# Decay of a thermal mode

An initial cosine profile decays by thermal diffusion. The left panel shows the final field. The right panel tracks the maximum temperature at each saved time.

## Run the model

Open [the project](project.pprj) in Pentarnion Studio. Select [the model](builder-transient-heat.p) and choose **Run File**. Check the values in the Command Window and compare the two panels.

## Try it in Model Builder

Set `save_every` to 5 instead of 10. The trace should contain nine samples instead of five. The integration still takes forty steps. Set the frame option in `mpplot` to 1 to inspect the initial state and update the title accordingly. Apply the change and choose **Solve**. To run the edited script separately, choose **Send to Editor** and then **Run File**.

## Numerical check

The exact maximum is $300+20\exp(-0.1\pi^2t)$ K. The sampled maximum must stay within 0.4 K of this value. The total stored energy changes by less than 0.000001 J.
