# Branched cell kinetics

A forked process and a spherical body form one connected conducting volume. Membrane channel density varies across the branches. Exterior faces exchange ions with a finite, well-mixed bath.

## Run the study

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [cell-branched-kinetics.p](cell-branched-kinetics.p). To inspect the fields, choose **Model Builder → New model → Electrochemistry and cells → Branched cell kinetics** and select **Run Checks**.

## Check the result

Compare the two branches in the gate view. Open fractions must remain in (0, 1) and differ by more than 0.001. The mean voltage rises from −65 mV. Total moles in the bath and cell must agree with the initial amount to within 10⁻⁹ relative error.

## Explore the model

Reduce heterogeneity to study the contribution of the initial concentration gradient. Gate values are area averages on the boundary. Interior vertices without a gate are shown as zero.

These parameters describe an idealised numerical experiment. See the [multiphysics guide](../../../../docs/multiphysics-modelling.md) for the equations and units.
