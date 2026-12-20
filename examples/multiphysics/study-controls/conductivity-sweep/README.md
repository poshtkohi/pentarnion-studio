# Thermal conductivity sweep with continuation

Compare 29 possible slab conductivities under the same heat flux. Continuation gives the solver the previous temperature field as its next initial guess.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [conductivity-sweep.p](conductivity-sweep.p) and choose **Run File**.

## Sweep one material property

A 1 m slab has its left face held at 300 K. The right face receives an inward heat flux of 12 W/m². The other edges are insulated. The sweep varies `kappa` from 1 to 8 W/(m K) in increments of 0.25.

Each row of `sweep.parameters` corresponds to the same row of `sweep.table`. For the selected temperature field the table contains the spatial mean, minimum, maximum and integral of the volume source.

## Read the curves

The exact solution in kelvin is $T(x)=300+12x/\kappa$. The peak rise is $12/\kappa$ K and the mean rise is $6/\kappa$ K. The peak falls from 12 K to 1.5 K across the sweep. The volume source integral stays zero because the heat enters through a boundary.

The left panel displays the last case, with conductivity 8 W/(m K). The right panel compares both rises for all cases. The assertions verify every row. Try clustering the input values near the low-conductivity end, where the peak changes fastest.

For a wall with several materials see [composite heat transfer](../../heat-transfer/composite-heat-transfer/README.md).
