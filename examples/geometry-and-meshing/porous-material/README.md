# Heat flow through a porous hexagon

How closely do planar facets reproduce a curved pore wall? This example measures both the porosity error and the temperature error for a solid with 19 through-pores.

![Hexagonal heat spreader with a triangular array of bores](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [porous-material.p](porous-material.p). The calculation uses OpenCASCADE, Gmsh, native callbacks and the volume finite element solver.

## Build the lattice

The central pore is surrounded by rings of six and twelve neighbours. The two integer indices in the nested loops step along directions separated by 60°. A distance check keeps each pore inside the hexagon and prevents neighbouring bores from meeting. The script cuts the circles from one planar profile, then extrudes the perforated region.

With radius $r$ and hexagon side length $s$, the exact void fraction is

$$
\phi=\frac{19\pi r^2}{3\sqrt{3}\,s^2/2}.
$$

The script also measures the missing volume fraction in the tetrahedral model. With the default parameters, the CAD value is about **29.2%** and the mesh value is about **27.5%**. Straight chords leave extra material around the holes.

## Check axial conduction

The end faces have prescribed temperatures of zero and one. All pore walls and outer side faces have zero normal heat flux. On the ideal geometry, the steady dimensionless temperature is $T=z/H$, where $H$ is the thickness. The script identifies both end faces from their vertical coordinate bounds and checks the three-dimensional solution against this field.

The default root mean square temperature error is about **0.00020**. This small error can coexist with a visible porosity error because the temperature varies along the axis of each bore. Change the mesh size from `0.22*pitch` to `0.25*pitch` and compare both measures. Very fine meshes can reach the script work budget or the 16,384-tetrahedron solver limit.

[Geometry and Meshing guide](../../../docs/geometry-and-meshing.md)
