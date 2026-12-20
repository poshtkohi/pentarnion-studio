# Radial conduction in a spherical shell

Use an exact harmonic field to study radial conduction in a hollow sphere. The benchmark separates interpolation of the temperature from approximation of the curved walls.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-spherical-shell.p](adaptive-spherical-shell.p) and choose **Run File**.

## Prescribe data on the actual boundary

The nominal inner and outer radii are 0.5 m and 1 m. In three dimensions the exact harmonic profile is

$$
T(r)=260+\frac{40}{r},\qquad r=\sqrt{x^2+y^2+z^2}.
$$

It gives 340 K at the inner radius and 300 K at the outer radius. The tetrahedral mesh approximates both spheres by planar faces. New edge midpoints remain on these faces. Applying the exact formula at their actual radii keeps the analytical function valid on the faceted domain.

## Inspect the interior

The left panel shows the recovery indicator on the exterior. The right panel samples temperature along the positive z axis, from 0.52 m to 0.92 m. The script checks the maximum discrepancy along that line and independently at all mesh nodes.

This is a linear P1 calculation. To assess curved geometry accuracy, regenerate the initial CAD mesh at a smaller size and repeat.

Related project · [Space charge between capacitor plates](../adaptive-capacitor/README.md)
