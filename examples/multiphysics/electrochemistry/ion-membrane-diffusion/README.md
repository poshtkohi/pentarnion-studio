# Salt diffusion through a selective membrane

Open [project.pprj](project.pprj), select [ion-membrane-diffusion.p](ion-membrane-diffusion.p) and choose **Run File**. For the model tree, choose **Modelling → Open from Editor**.

A thin membrane at 5 micrometres is ten times more permeable to the cation than the anion. Each side contains an electroneutral 1:1 salt. At open circuit both ions have the same molar flux and their charge fluxes cancel.

The expected salt flux is **0.00257143 mol/(m² s)**. The membrane accounts for 32.080 mV of the 38.730 mV potential difference. The distance trace repeats the membrane location to show the two one-sided limits. A continuously interpolated colour map on a coarse display mesh would smear that jump.

Set both permeabilities to the same value to remove the selective voltage jump. Update the resistance and jump checks when changing those inputs.

## Resolution

The transport equations use a one-dimensional channel in SI units. The unit square displays the solution. Change `intervals` to refine the channel, and the `cadmesh` size to change only the display resolution.
