# Locking in a nearly incompressible solid

A soft cantilever bends under a 100 Pa end traction. At Poisson ratio 0.4999, even a tiny volume change costs a great deal of energy. Low-order displacement elements can become artificially stiff.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [nearly-incompressible-solid.p](nearly-incompressible-solid.p) with **Run File**.

## Compare the same mesh

All three runs use plane strain, the same triangular mesh and the same end load.

| Curve | Displacement | Pressure | Tip motion on the supplied mesh |
| --- | --- | --- | ---: |
| P1 | Linear | No independent field | 4.93 mm |
| P2 | Quadratic | No independent field | 19.41 mm |
| Mixed | Quadratic | Linear | 19.75 mm |

Compare P1 with P2 to see the effect of raising displacement order. Then compare P2 with Mixed to isolate the change in formulation. The script checks the tip motions and the 100 N resultant support force.

The drawing magnifies displacement by a factor of 20 and uses different horizontal and vertical axis scales. The numbers above are a mesh comparison. Halving the target edge size from 0.31 to 0.155 m gave 19.67 mm for P2 and 19.81 mm for Mixed in a local check. Refine further before using a tip value as a converged result.
