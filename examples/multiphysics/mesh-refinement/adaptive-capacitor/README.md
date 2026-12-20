# Space charge between capacitor plates

A uniform volume charge bends the potential between two electrodes. Refine every tetrahedron and compare the computed mean potential with the exact value.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-capacitor.p](adaptive-capacitor.p) and choose **Run File**.

## Estimate the potential before solving

The gap $d$ is 4 mm. The faces perpendicular to the x axis are at 10 V and 0 V. The other faces carry zero normal displacement. With constant permittivity $\varepsilon$ and charge density $16\varepsilon/d^2$, Poisson's equation gives

$$
\phi(x)=10(1-a)+8a(1-a),\qquad a=x/d.
$$

The exact mean is $19/3$ V. The 2 mm by 2 mm electrode faces enclose a total volume charge of 0.2832 pC. Coordinates passed to the mesh generator are in millimetres. Returned field coordinates are in metres.

## Assess convergence

`mpconvergence` starts from the supplied mesh and allows two uniform refinements. The left panel shows the potential on the exterior. The right panel follows the mean potential with increasing tetrahedron count.

Three levels give two successive changes in the mean. Halving the element size on each pass gives an observed order from the base-2 logarithm of the ratio of these changes. Expect a value near two in column 8 of the last history row. A 1% stopping test applies to both the mean and the full potential field.

The script also compares each nodal value with the quadratic solution. The residual scale for charge balance is small, so the stationary solve uses an absolute tolerance of $10^{-21}$ C.

Related project · [Joule heating in a graded sheet](../adaptive-joule-heating/README.md)
