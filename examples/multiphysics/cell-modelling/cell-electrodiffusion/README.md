# Intracellular and extracellular transport

A shared membrane separates the inner cell from an extracellular shell. A binary, monovalent salt diffuses in the two electroneutral volumes. Local channel currents and capacitive charge couple their potentials.

## Run the study

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [cell-electrodiffusion.p](cell-electrodiffusion.p). To inspect the fields, choose **Model Builder → New model → Electrochemistry and cells → Intracellular and extracellular transport** and select **Run Checks**.

## Check the result

The bath remains more concentrated than the cell at 50 ms. The mean membrane voltage rises from −65 mV. The checks bound the relative solute drift by 10⁻⁹ and accumulated charge defect by 10⁻¹⁷ C.

## Explore the model

Cut through the centre in Results to see the interior field. Bulk voltage uses the bath mean as its reference. The membrane voltage trace uses paired cell and bath values on each face before averaging, so it preserves the jump at the membrane.

These parameters describe an idealised numerical experiment. See the [multiphysics guide](../../../../docs/multiphysics-modelling.md) for the equations and units.
