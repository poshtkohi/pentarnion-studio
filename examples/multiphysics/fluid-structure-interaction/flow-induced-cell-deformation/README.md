# Deformation of an elastic cell layer under flow

Calculate pressure-driven flow over a soft, bonded layer. The fluid and plane-strain meshes share a flat physical interface and use different element sizes. Parameters describe a scaled mechanical test.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [flow-induced-cell-deformation.p](flow-induced-cell-deformation.p) with **Run File**.

## Check both force components

The fluid exerts shear in the flow direction and compresses the layer. The support reaction should oppose the complete force on the fluid wall. The prescribed outlet pressure defines the pressure reference. Changing both end pressures by the same amount can change the normal load even if the pressure drop is unchanged.

The left panel shows the deformation magnified 20 times. The right panel gives physical surface displacements. The transfer is one-way. The fluid was solved on the original channel and the calculated displacement does not alter its geometry.
