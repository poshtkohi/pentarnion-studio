# A pyramidal neuron with branching dendrites

The example turns a table of points and parent indices into one connected solid. The soma, long apical tree and shorter basal branches share a single interior. Tapering limbs and rounded junctions make the changes in radius visible.

![Tapered apical and basal branches around a central cell body](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio with OpenCASCADE and Gmsh. Select [neuron-with-dendrites.p](neuron-with-dendrites.p) and choose **Run File**. The repeated Boolean unions take several seconds.

## Read the centreline table

The geometry is synthetic. The coordinates and radii use micrometres.

| Column | Meaning |
| --- | --- |
| 1 | Index of the preceding point on this branch. The root uses 0. |
| 2–4 | Position in three dimensions |
| 5 | Radius of the taper at this point |

Each row after the first adds a segment. The parent must occur earlier in the table. The script expects decreasing radii and a nonzero displacement in the XY plane. A separate parameter controls the spherical soma. `joint_scale` enlarges the spheres at the segment ends so adjacent limbs overlap.

## Follow a path

The distance from the root to a point is the distance to its parent plus the length of the new segment. Counting children identifies the terminal points. The default tree contains 20 points, 19 segments and 11 tips. Total centreline length is about 115.83 µm and the longest root-to-tip path is about 24.87 µm. These lengths include the portions embedded in the soma.

Try moving row 8 further along the apical direction. The endpoint moves, its path length increases and the terminal count stays fixed. Check that the new branch clears its neighbours.

## Interpret the mesh

The script compares the boundary representation with the volume of its tetrahedra. It also reports the exterior area per volume, which changes as the tree gains or loses fine branches. With the default dimensions, the CAD volume is about 311.84 µm³ and the mesh differs by about 3.6% in the reference run.

Check `grid.min_quality` near narrow junctions and repeat at smaller `h` before using the mesh for field calculations. The volume check alone cannot validate electrical behaviour. This tutorial covers geometry and mesh construction.
