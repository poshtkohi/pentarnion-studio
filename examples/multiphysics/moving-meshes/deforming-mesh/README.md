# A flexible wall and local mesh refinement

Open [project.pprj](project.pprj) in Pentarnion Studio, select [deforming-mesh.p](deforming-mesh.p) and choose **Run File**.

The top edge of a 2 m by 1 m channel bows down by 0.12 m at its centre. An auxiliary elasticity solve smooths the mesh displacement inside the channel. Its Poisson ratio controls mesh smoothing. The imposed shape is independent of any physical wall stiffness.

At 1 s the height is $1-0.12x(2-x)$. Integrating from 0 to 2 gives a final volume of 1.84 m³ at unit depth. Both panels use the same mean-ratio colour scale. A value near one indicates a nearly equilateral triangle.

The high quality threshold makes the refinement visible on a small mesh. Inspect the final element shapes and the remesh count. Subdivision improves resolution but does not guarantee a higher minimum quality. Try a threshold of zero to keep the original connectivity and remove the remesh-count assertion.
