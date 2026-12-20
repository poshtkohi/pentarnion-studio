# Boolean operations on a drilled solid

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [solid-operations.p](solid-operations.p). Use a build with OpenCASCADE and the Gmsh executable available.

![Boolean operations on a drilled solid](preview.png)

Two overlapping blocks form a single solid. The overlap check explains why adding the volumes of the blocks would overestimate the union. A cylinder removes a through-hole.

The script builds both a triangular skin and a tetrahedral volume mesh. Only the latter fills the domain. Reduce the target sizes to resolve the circular wall more closely.
