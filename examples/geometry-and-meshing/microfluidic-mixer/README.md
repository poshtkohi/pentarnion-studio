# Serpentine microfluidic mixer

Two inlet streams meet at a junction, travel round two bends and divide around six staggered posts. This model represents the **fluid volume**. In the plot the empty circular passages are the footprints of the solid posts.

![Two inlet arms feeding a meandering channel with six posts](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [microfluidic-mixer.p](microfluidic-mixer.p). Use a build with OpenCASCADE and Gmsh.

## Follow the channel

1. Trace a single planar polygon with two inlet mouths of width `0.4*w` and a downstream channel of width `w`.
2. Cut the six disks before extruding the footprint through the channel depth.
3. Reduce the target element size at the junction from `0.21*w` to `0.12*w`. Inspect the inlet and outlet tags in the Command Window. The script finds them by face position so it can tolerate renumbering after edits.

## Check the result

The three runs, two bends and two inlets have a combined area of 24.6 times the squared channel width before the six disks are removed. The script checks this independent volume calculation against the CAD solid and checks the tetrahedral volume within 2%.

| Quantity | Default value |
| --- | ---: |
| Channel width | 0.8 mm |
| Depth | 0.28 mm |
| Flow at each inlet | 12 µL/min |
| Fluid volume | 4.230 µL |
| Nominal residence time | 10.57 s |

The nominal time equals fluid volume divided by total inlet flow. Double `inlet_flow` and check that this time halves while the mesh stays the same. Predicting the concentration distribution or mixing efficiency requires a flow and transport model.

[Geometry and Meshing guide](../../../docs/geometry-and-meshing.md)
