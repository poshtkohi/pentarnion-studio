# Nuclear calcium exchange

An initially depleted nucleus takes up a diffusing calcium tracer through a permeable envelope. The outer boundary is sealed. Both compartments have spatially resolved diffusion. The geometry is in micrometres and the values are illustrative.

## Run the study

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [cell-nuclear-calcium.p](cell-nuclear-calcium.p). To inspect the fields, choose **Model Builder → New model → Electrochemistry and cells → Nuclear calcium exchange** and select **Run Checks**.

## Check the result

The two concentration means approach one another. The nuclear mean rises above 0.1 mol/m³ and stays below the cytoplasmic mean at 50 ms. The relative drift of total moles must stay below 10⁻⁹.

## Explore the model

Set the envelope permeability to zero to isolate the nucleus. The uptake check should then fail. Use the compartment traces for amounts and means. The nodal view averages adjacent tetrahedra at the interface.

These parameters describe an idealised numerical experiment. See the [multiphysics guide](../../../../docs/multiphysics-modelling.md) for the equations and units.
