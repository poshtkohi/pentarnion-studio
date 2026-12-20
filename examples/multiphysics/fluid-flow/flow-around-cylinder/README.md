# Drag and lift on a cylinder at Reynolds number 20

A steady laminar flow passes a cylinder placed 5 mm below the midline of a 0.41 m high channel. This small asymmetry matters when comparing lift.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [flow-around-cylinder.p](flow-around-cylinder.p) with **Run File**.

## Check forces against DFG 2D-1

The [DFG benchmark](https://wwwold.mathematik.tu-dortmund.de/~featflow/en/benchmarks/cfdbenchmarking/flow/dfg_benchmark1_re20.html) uses the mean inlet speed and cylinder diameter. The reference drag and lift coefficients are approximately 5.579535 and 0.010619. The front-to-back pressure difference is about 0.11752 Pa. Surface integration and probe interpolation have separate discretisation errors.

This short run uses a local refinement box and an open stress outlet. The checks allow 5% relative error in drag and 0.005 Pa absolute error in pressure difference. The much smaller lift comes from cancellation around the cylinder. Its absolute tolerance of 0.02 is a coarse check, too loose to establish even the sign of the reference lift.

To assess convergence, vary the local element size around its default of 0.007 m, then refine the background mesh. Keep the geometry and inlet profile unchanged. Compare absolute lift errors and test sensitivity to the outlet condition before interpreting lift.

The left panel zooms in on the obstacle. The right panel starts 2 mm downstream of the cylinder and follows the velocity on the line through its centre.
