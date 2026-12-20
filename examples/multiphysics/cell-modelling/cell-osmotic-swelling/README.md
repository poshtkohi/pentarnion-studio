# Osmotic swelling

The cell takes up water from a finite bath. Osmotic pressure, a concentration-dependent elastic modulus and radial viscous resistance determine the volume change. Membrane area and concentration feed back into the charge balance and stretch alters gating.

## Run the study

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [cell-osmotic-swelling.p](cell-osmotic-swelling.p). To inspect the fields, choose **Model Builder → New model → Electrochemistry and cells → Osmotic swelling** and select **Run Checks**.

## Check the result

The ratio of final to initial volume exceeds one and agrees with the cube of the radius ratio within 10⁻¹⁰. The script also checks solute conservation and capacitive charge balance.

## Explore the model

Select displacement in Results to inspect the motion. The first panel plots the signed x component in reference coordinates. Deformation is uniform scaling about the centroid. This reduced model assumes radial flow and cannot predict local bending or buckling.

These parameters describe an idealised numerical experiment. See the [multiphysics guide](../../../../docs/multiphysics-modelling.md) for the equations and units.
