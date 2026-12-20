# One-dimensional interpolation

Open [project.pprj](project.pprj) in Pentarnion Studio and run each source file using **Run File**.

- [Spline and periodic interpolation](spline-and-periodic.p) checks exact cubic reproduction, natural endpoint conditions and value/derivative continuity across a periodic seam.
- [Shape-preserving interpolation](shape-preserving.p) checks monotonicity with PCHIP, straight-line reproduction with Akima and modified Akima, and the three nonperiodic boundary policies.

The scripts display their numerical results and verify them with assertions.
