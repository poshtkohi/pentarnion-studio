# Nernst equilibrium across a channel

Open [project.pprj](project.pprj), select [ion-equilibrium.p](ion-equilibrium.p) and choose **Run File**. For the model tree, choose **Modelling → Open from Editor**.

The two ends of a 10 micrometre channel are held at 100 and 10 mol/m³. The potential rises from left to right. Electrical migration then opposes diffusion until their fluxes cancel.

The script compares the predicted voltage to the Nernst equation and checks the flux on every segment. At 298.15 K the voltage is **59.159 mV** and the current density vanishes to numerical precision. The concentration at the midpoint is the geometric mean, approximately 31.62 mol/m³.

For a driven channel, add `voltage=0` to the options and replace the zero-current checks with a check for positive flux. The concentration becomes linear.

## Resolution

The transport equations use a one-dimensional channel in SI units. The unit square displays the solution. Change `intervals` to refine the channel, and the `cadmesh` size to change only the display resolution.
