# Transport in a branched cell with organelles

A nucleus and two vesicles share a branching cytoplasm. A tracer starts in the cytoplasm, with a larger concentration on the eastern side of the cell. Each enclosed compartment communicates with the cytoplasm through its own wall.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [branched-cell-organelles.p](branched-cell-organelles.p). The first panel colours the cytoplasm at 1 s. The second compares the mean concentrations of the three enclosed compartments.

## From geometry to compartments

This example extends the [branched cell geometry](../../../geometry-and-meshing/branched-cell/README.md) with two idealised vesicles, following the [organelle example](../../../geometry-and-meshing/cell-with-organelles/README.md). It preserves the shape ratios while scaling each micrometre of the geometry to one model metre. The transport parameters are illustrative and do not describe a calibrated biological system.

The model builds the soma and tapered processes, combines the three disjoint inclusions, then fragments the whole body once. `cadgroups` exposes the x bounds of each region. The code uses these bounds to recover the material tags instead of depending on the numbering assigned during meshing. Three nonoverlapping selection boxes pick out the internal walls.

| Compartment | Initial concentration (mol/m³) | Diffusivity (m²/s) | Wall permeability (m/s) |
| --- | ---: | ---: | ---: |
| Cytoplasm | 1 + 0.04 x | 1.0 | Sealed exterior |
| Nucleus | 0 | 0.5 | 0.1 |
| Western vesicle | 0 | 0.5 | 0.4 |
| Eastern vesicle | 0 | 0.5 | 0.4 |

## Compare the three responses

The two vesicles have the same radius and the same permeability. The higher initial concentration on the eastern side favours the eastern vesicle. The larger nucleus has a lower area-to-volume ratio and a less permeable wall. Its mean concentration rises more slowly.

The script checks the sum of all four meshed volumes, the signed exchange rates and the total tracer inventory over time. The numerical checks use the meshed volumes because planar triangles approximate curved walls. To inspect one compartment, replace `mpplot(sol)` with `mpplot(eastern)`.

Try reversing the initial gradient and checking whether the vesicle ordering reverses. For a state-dependent gate on the nuclear envelope, see [transport across a nuclear envelope](../cell-with-nucleus/README.md).
