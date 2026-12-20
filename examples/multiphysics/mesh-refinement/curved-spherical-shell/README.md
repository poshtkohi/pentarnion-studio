# Radial heat flow through a curved spherical shell

The interior and exterior of this shell have radii 0.5 m and 1 m. A curved mesh improves the geometry and a quadratic field improves interpolation. Check the two effects separately.

Open [project.pprj](project.pprj), select [curved-spherical-shell.p](curved-spherical-shell.p) and choose **Run File**.

## Predict the temperature

The radial part $260+40/r$ gives 340 K and 300 K at the ideal inner and outer walls. The added term $10x$ is also harmonic. It produces a temperature gradient across the visible wall and vanishes on the probe axis. Its integral over the ideal shell is zero, so the volume mean remains

$$\overline{T}=260+40\frac{\int_{1/2}^1 r\,dr}{\int_{1/2}^1 r^2\,dr}=260+\frac{360}{7}\ \mathrm{K}.$$

The script evaluates the wall data at each node's actual radius. Across the outer surface the exact temperature varies from 290 to 310 K. Check the interior on the second panel, where the signed discrepancy is sampled along a radius.

## Separate geometry and interpolation

Compare both mesh volumes with the CAD volume. The shell mean retains some geometry error because polynomial faces approximate the two spheres. Repeat at a smaller target size to see how both the volume and the radial comparison change.

Related project · [Refine a faceted shell](../adaptive-spherical-shell/README.md)
