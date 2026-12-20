# An elliptic solve on an extruded domain

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [volume-fem.p](volume-fem.p). Use a build with OpenCASCADE and the Gmsh executable available.

![An elliptic solve on an extruded domain](preview.png)

The mesh passes directly to `femsolve3`. All exterior facets take the prescribed exact solution as Dirichlet data. The constant forcing is the negative Laplacian of that quadratic field.

The integrated error should be very small because the second-order space contains the exact polynomial. Compare with `order=1` after relaxing the error assertion. Native callback compilation can take longer on the first run.

The second solve locates the top and bottom of the prism by their vertical coordinates. The bottom is held at zero, the top receives unit outward flux, and the sides are insulated. The exact solution is the vertical coordinate z. This tests the boundary mapping independently of the order in which the mesher numbers the faces.
