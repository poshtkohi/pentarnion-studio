# Conduction through two materials

Two equal layers have conductivities of 2 and 4 W/(m K). Perfect contact makes the temperature continuous at their interface. The slope changes because the heat flux stays constant.

## Run the model

Open [the project](project.pprj) in Pentarnion Studio. Select [the model](builder-layered-wall.p) and choose **Run File**. Check the values in the Command Window and compare the two panels.

## Try it in Model Builder

Change `k_right` from 4 to 2. The kink in the profile should disappear and the interface temperature should move from 310 K to 320 K. Apply the change and choose **Solve**. To run the edited script separately, choose **Send to Editor** and then **Run File**.

## Numerical check

The model checks for an interior interface. It compares both the interface temperature and the element fluxes with the prediction from two thermal resistances in series.
