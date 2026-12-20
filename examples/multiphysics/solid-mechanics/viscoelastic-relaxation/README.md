# Stress relaxation at fixed extension

Open [project.pprj](project.pprj) in Pentarnion Studio and run [viscoelastic-relaxation.p](viscoelastic-relaxation.p) with **Run File**.

The right edge moves 0.01 m before the first frame and stays there. Setting the initial displacement throughout the square to the exact affine field avoids launching a stress wave. The displacement remains constant while the stored energy falls.

## Separate the springs

The instantaneous Young modulus is 1,000 Pa. A 400 Pa spring remains loaded indefinitely. A second spring of 600 Pa is in series with a dashpot and carries progressively less load. Its relaxation time is 0.25 s. Zero Poisson ratio eliminates transverse contraction.

At a held axial strain of 0.01 the stress is $4+6\exp(-t/0.25)$ Pa. Splitting the stored energy between the two springs in the unit volume gives

```math
U(t)=0.05\left(0.4+0.6\exp(-2t/0.25)\right)\;\mathrm{J}.
```

## Read the result

The left panel magnifies the fixed displacement ten times. The right panel approaches 0.02 J as the relaxing spring unloads. The script checks the full stored-energy history against the analytical expression and verifies that the kinetic energy remains negligible.
