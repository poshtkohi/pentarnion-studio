# Electroosmotic flow in a charged slit

Open [project.pprj](project.pprj), select [ion-electroosmosis.p](ion-electroosmosis.p) and choose **Run File**. For the model tree, choose **Modelling → Open from Editor**.

A field of 1000 V/m drives the diffuse charge near two negatively charged walls. The transverse ion distributions follow the steady Poisson–Nernst–Planck equations. The resulting electric force drives fully developed Stokes flow parallel to the slit.

The expected centre speed is **17.374 micrometres/s**, close to the wide-slit limit of 17.375 micrometres/s. The mean speed is 15.721 micrometres/s. The current density includes ion migration and advection.

The gap runs along the vertical coordinate. Reverse the electric field to reverse both the flow and the current. Reverse the sign checks and reference velocity as well.

## Resolution

The transport equations use a one-dimensional channel in SI units. The unit square displays the solution. Change `intervals` to refine the channel, and the `cadmesh` size to change only the display resolution.
