# Scattered-data interpolation and approximation

Open [project.pprj](project.pprj) in Pentarnion Studio and run each script.

- [Scattered linear interpolation](scattered-linear.p) reproduces affine fields on a triangle and tetrahedron. It also demonstrates nearest-neighbour fallback outside the convex hull.
- [Scattered approximation](scattered-approximation.p) evaluates inverse-distance weighting and Gaussian radial-basis interpolation. It compares exact reconstruction with a positively smoothed approximation.

Each observation is a point-coordinate row and one associated field sample.
