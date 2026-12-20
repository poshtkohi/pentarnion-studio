# Equilibrium and charging of a double layer

Open [project.pprj](project.pprj), select [ion-double-layer.p](ion-double-layer.p) and choose **Run File**. For the model tree, choose **Modelling → Open from Editor**.

Compare two boundary conditions for the same 80 nm channel filled with 1:1 electrolyte at 1 mol/m³.

1. **Reservoir equilibrium.** A wall at −25 mV attracts cations. The concentration approaches the bath value over a characteristic Debye length of 9.619 nm.
2. **Blocking electrodes.** Start with a uniform salt and step the right electrode to +50 mV. Neither ion can leave. The transient solver advances both continuity equations and Poisson's equation together using conservative face fluxes and backward Euler.

At 2 microseconds the left electrode carries about −1.821 mC/m². Check the equal and opposite electrode charges and the conservation of both ionic inventories. To assess time discretisation, double `steps` while keeping `duration` fixed.

## Resolution

The transport equations use a one-dimensional channel in SI units. The unit square displays the solution. Change `intervals` to refine the channel, and the `cadmesh` size to change only the display resolution.
