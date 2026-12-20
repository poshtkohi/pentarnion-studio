# Time-dependent reaction and step refinement

Open [project.pprj](project.pprj) in Pentarnion Studio and run [transient-reaction.p](transient-reaction.p). The first panel compares the exact concentration with two implicit methods. The second shows why curves that almost coincide can still differ in accuracy.

## Isolate the time integration

A closed, uniform sample starts at 1 mol/m³. The source uses the current time `t` in seconds and the concentration `u` in mol/m³. With the rate coefficients expressed in SI units, the numerical values satisfy

```text
du/dt = t − u,    u(0) = 1
u(t)  = t − 1 + 2 exp(−t)
```

Spatial diffusion contributes zero for this uniform solution. The sample occupies 1 m³ and has unit capacity, so the stored amount in moles has the same numerical value as the concentration.

## Compare the final errors

| Method | Step (s) | Absolute error at 1 s (mol/m³), approximately |
| --- | ---: | ---: |
| Backward Euler | 0.1 | 0.03533 |
| BDF2 | 0.1 | 0.003339 |
| BDF2 | 0.05 | 0.000795 |

The first BDF2 step uses backward Euler. Halving the step reduces the final BDF2 error by about a factor of four, consistent with second-order convergence here. The script checks the reduction and the discrete balance. If you change the step sizes, update the two final sample indices as well.

See [transient heat diffusion](../../heat-transfer/transient-heat/README.md) for a test with spatial variation.
