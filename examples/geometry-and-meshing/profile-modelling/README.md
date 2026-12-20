# From planar profiles to solids

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [profile-modelling.p](profile-modelling.p). Use a build with OpenCASCADE and the Gmsh executable available.

![From planar profiles to solids](preview.png)

Compare four ways to build a solid. Extrusion moves a triangle, revolution turns a rectangle around a line, loft joins circular sections of unequal radii and sweep follows a line of length two.

The four panels show the surfaces. The script checks volume preservation under rotation and translation, and compares the volume of the loft with that of the straight sweep.
