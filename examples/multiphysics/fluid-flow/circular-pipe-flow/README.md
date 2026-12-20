# Poiseuille flow through a circular pipe

Solve a 3D pipe problem with an exact quadratic axial velocity. Both ends impose a developed profile so the short pipe has no entrance region. The left panel cuts across the tube halfway along its length. Set `show_tubes=true` near the top of the script to draw nine streamtubes instead. Colour gives the speed along each streamline. Each tube has the same display radius so you can compare the centre and the wall region.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [circular-pipe-flow.p](circular-pipe-flow.p) with **Run File**.

## Separate shape and field errors

For radius 0.5 m and peak speed 1 m/s, the exact flow rate is $\pi/8$ m³/s. The wall is curved, so choose quadratic geometry when generating the mesh. A quadratic field in physical coordinates need not be quadratic in the reference element after a curved mapping.

The script compares the outlet rate with the exact result and probes the axial speed along 41 radii. The right panel reports signed error in mm/s. Repeat with a smaller element size to check sensitivity to wall geometry.
