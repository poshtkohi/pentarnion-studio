# Electrical conduction in a helical coil

A circular wire follows three turns of a helix. The script compares the voltage predicted by a three-dimensional conduction model with a simple straight-wire estimate.

![Three-turn swept helical conductor](preview.png)

Open [project.pprj](project.pprj) and choose **Run File** on [helical-coil.p](helical-coil.p). The project uses OpenCASCADE, Gmsh, the native compiler and `femsolve3`.

## Separate the two approximations

- **The path.** Each turn has 20 straight segments with mitred joints. The first chord fixes the orientation of the circular section. The complete path measures about 94.83 mm, compared with 95.21 mm for the ideal helix.
- **The mesh.** Straight tetrahedral facets approximate the circular boundary. The script compares the mesh volume with the swept volume of about 190.66 mm³. Reduce `h` to improve the boundary approximation while keeping the path fixed.

## Read the electrical result

The lower terminal is grounded. Current enters the upper terminal at 0.5 A/mm². The lateral surface is insulated and the conductivity is 58,000 S/mm. The figure shows the mesh. The Command Window reports a peak nodal voltage of about **0.790 mV**.

For a straight wire with current density $J$, conductivity $\sigma$ and length $L$, the voltage drop is $JL/\sigma$. Using the chord length gives **0.817 mV**. This comparison checks the scale of the result. Bends redistribute current, and the discrete mesh changes the terminal geometry. The model treats steady conduction only.

## Try one change

Set `turns=2` and run again. The predicted peak drops to about **0.527 mV**. The terminal search assumes a whole number of turns and uses the narrow y extent of the two caps. Inspect the groups after changing the pitch or wire radius. See the [meshing guide](../../../docs/geometry-and-meshing.md) for the solver limits.
