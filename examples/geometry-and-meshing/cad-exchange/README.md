# Exchange CAD geometry and export a VTK mesh

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [cad-exchange.p](cad-exchange.p). Use a build with OpenCASCADE and the Gmsh executable available.

![Exchange CAD geometry and export a VTK mesh](preview.png)

The first run writes `oval-part.brep`, `oval-part.step` and `oval-part.vtk` to the project folder. Later runs reuse the files. Run a fresh copy in a writable folder when changing the model.

The two CAD files preserve the shape for remeshing. The VTK file stores one discretisation. Compare the three printed volumes after import to detect unexpected scaling or geometry loss.
