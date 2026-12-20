# Internal pressure in a spherical shell

A cavity of radius 0.5 m carries 100 kPa of pressure. The outer radius is 1 m and the outer wall is free. Three symmetry planes reduce the problem to an octant.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [pressurised-spherical-shell.p](pressurised-spherical-shell.p) with **Run File**.

## Check the radial displacement

The octant uses curved elements and a quadratic displacement field. The script finds the cavity by the bounding box of the whole face. Picking boundary elements individually by position could also load the symmetry cuts.

With radius $r$ in metres, $E=10^8$ Pa and $\nu=0.25$, Lamé’s solution reduces to

$$
u_r(r) = \frac{10^5}{7E}\left(0.5r+\frac{0.625}{r^2}\right).
$$

The comparison uses 41 interior points along the diagonal. The maximum difference must stay below 8% of the first analytical sample. The left panel enlarges the motion 100 times. The right panel subtracts the exact radial displacement from each numerical solution and plots the difference in micrometres. The script checks that quadratic displacement reduces the maximum sampled error relative to linear displacement on the same curved mesh.
