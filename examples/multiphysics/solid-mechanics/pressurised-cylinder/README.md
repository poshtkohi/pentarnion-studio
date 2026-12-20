# Plane strain in a pressurised cylinder

A cavity of radius 0.5 m carries 100 kPa of pressure. The outer radius is 1 m and the outer wall is free. The cylinder is long and axially constrained, so the cross-section uses plane strain.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [pressurised-cylinder.p](pressurised-cylinder.p) with **Run File**.

## Check the radial displacement

The quarter section uses curved elements and a quadratic displacement field. The script finds the cavity by the bounding box of the whole arc. Picking boundary elements individually by position could also load the symmetry cuts.

With radius $r$ in metres, $E=10^8$ Pa and $\nu=0.25$, Lamé’s solution reduces to

$$
u_r(r) = \frac{1.25\times 10^5}{3E}\left(0.5r+\frac{1}{r}\right).
$$

The comparison uses 41 interior points along the diagonal. The maximum difference must stay below 2% of the first analytical sample. The left panel enlarges the motion 100 times. The right panel subtracts the exact radial displacement from each numerical solution and plots the difference in micrometres. The script checks that quadratic displacement reduces the maximum sampled error relative to linear displacement on the same curved mesh.
