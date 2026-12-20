# Axial conduction in a curved cylinder

A conducting cylinder is held at 10 V at the bottom and 0 V at the top. The side wall is insulated. Check whether the geometric approximation preserves a nearly axial electric field.

Open [project.pprj](project.pprj), select [curved-cylinder.p](curved-cylinder.p) and choose **Run File**.

## Compute the reference current

The radius is 1 m and the height is 2 m. At conductivity 2 S/m the potential $V=10-5z$ V gives current density $10\ \mathrm{A/m^2}$ in the positive axial direction. The top current should approach $10\pi$ A.

## Read the checks

- Compare the straight and curved mesh volumes with the CAD value $2\pi$ m³.
- The second panel shows the signed voltage error in millivolts on the axis and on a parallel line at radius 0.85 m. The deviation from the axial profile reveals geometric effects near the wall.
- `mpflux` reports outward current through the top. Compare this quantity separately with the analytical current because it depends on normals, gradients and the cap area.

Related project · [A curved spherical shell](../curved-spherical-shell/README.md)
