# Shared interfaces and material groups

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [partitioned-domains.p](partitioned-domains.p). Use a build with OpenCASCADE and the Gmsh executable available.

![Shared interfaces and material groups](preview.png)

The central cube occupies one eighth of the outer volume. Partitioning keeps two material regions and one conforming interface. The figure displays the exterior. The reported interface triangles describe the internal surface.

The example maps the two generated region tags to 101 and 102. Determine which region is which from the geometry before assigning physical properties. Entity numbers can change after CAD edits.
