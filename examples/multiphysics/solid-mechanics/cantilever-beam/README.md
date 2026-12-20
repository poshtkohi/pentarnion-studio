# Bending of a clamped cantilever

How closely does a 2D solid follow the bending curve of a slender beam? The left end is fixed and a uniform downward traction acts at the right end.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [cantilever-beam.p](cantilever-beam.p) with **Run File**.

## Compare the tip and the support

The unit-thick beam has length 10 m, depth 1 m, modulus 2 GPa and second moment of area $I=1/12$ m⁴. The total load is 1,000 N. Beam theory predicts a downward displacement of $PL^3/(3EI)=0.002$ m at the tip. The plane-stress solution must fall within 5% of that prediction and recover a vertical support force of 1,000 N.

The left panel magnifies displacement 300 times and uses independent horizontal and vertical scales. The right panel compares the centreline deflection for linear and quadratic displacement on the same mesh. Beam theory neglects shear and the 2D stress field near the clamp, so some discrepancy can persist under refinement.
