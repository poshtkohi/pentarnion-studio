# A twisted turbine blade with a cooling bore

This example turns a cambered profile into a tapered blade, adds a mounting foot and cuts a straight cooling passage through both. All lengths are in millimetres.

![Twisted blade on a rectangular mounting foot](preview.png)

Open [project.pprj](project.pprj) and choose **Run File** on [turbine-blade.p](turbine-blade.p). The project uses OpenCASCADE and Gmsh.

## How the geometry is checked

The 24 profile points cluster near the leading and trailing edges. Copies of the root section taper to 68% of their initial size while turning through 30° about the quarter-chord axis. Three ruled lofts connect the four sections.

A section between two stations interpolates their corresponding points. For adjacent scale factors $a$ and $b$, relative rotation $\theta$, span increment $d$ and root area $A$, integration gives the segment volume

$$
V=\frac{Ad}{3}\left(a^2+ab\cos\theta+b^2\right).
$$

The sum should be **2,288.01 mm³**. This check can detect a loft that connects different profile stations. A second check adds the foot volume and subtracts the full cylindrical passage. A cut that breaks through the blade wall can fail this check.

## Inspect the mesh

The completed solid occupies about **3,212.04 mm³**. The target edge length drops from 1.3 mm to 0.52 mm near the cooling bore. Rotate the mesh to inspect the opening at the tip and compare the CAD and tetrahedral volumes in the Command Window.

Try a twist of 15° by setting `twist=15*pi_value/180`. Keep a modest turn between adjacent sections and check the bore clearance after changing the taper. The profile illustrates geometric modelling and carries no aerodynamic or cooling performance claim. See the [meshing guide](../../../docs/geometry-and-meshing.md) for local refinement options.
