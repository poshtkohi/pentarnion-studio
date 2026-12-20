# Selective transport through a gated membrane

Two solutes diffuse at the same rate in the same geometry. A single local gate controls both, yet the open membrane passes solute A ten times more readily than B.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [selective-membrane.p](selective-membrane.p). The map shows the receiving side for A at 1 s. The curves compare the two received amounts. A tenfold ratio of permeabilities need not give a tenfold ratio of amounts, since the two concentration gradients evolve differently.

## Couple a differential state and an algebraic constraint

At each point of the joint, `mpkinetics` supplies two equations. The dimensionless state g starts at zero and approaches one. The open fraction a must satisfy a constraint at each step.

```text
dg/dt = 2 (1 − g)
0     = a − g²
```

The exact gate at time t in seconds is **1 − exp(−2t)**. At 1 s the gate is approximately 0.865 and the open fraction is about 0.748. Specifying both initial values as zero is consistent with the constraint.

| Solute | Permeability (m/s) | Initial amount in the donor |
| --- | ---: | ---: |
| A | 0.6 a | 1 mol |
| B | 0.06 a | 1 mol |

Each transfer law multiplies its permeability by its own two-sided concentration jump. The two solutes have independent volume fields. Neither is consumed by the gate.

## Verify the result

The script compares the final mean gate with the exact solution, checks `a − g²` across every node and saved frame, and verifies that each solute retains a total of one mole. More A than B reaches the receiver and the final concentration jump is smaller for A at every matched interface point. To test symmetry, use the same positive coefficient for both solutes and check equality of both amounts and jumps within a numerical tolerance.

### Refine the time step

Keep the mesh, final time and BDF2 method unchanged. Change `step` and `save_every` together so the stored times stay 0.1 s apart. To reproduce the last column, display `abs(mpaverage(gate)-(1-exp(-2)))` after the solve. These are the results from the Windows Release build.

| Step (s) | Save every | A in the receiver at 1 s (mol) | Absolute error in mean g at 1 s |
| ---: | ---: | ---: | ---: |
| 0.025 | 4 | 0.12405505 | 2.866 × 10⁻⁵ |
| 0.0125 | 8 | 0.12412218 | 7.077 × 10⁻⁶ |
| 0.00625 | 16 | 0.12413991 | 1.764 × 10⁻⁶ |

Each halving reduces the gate error by about a factor of four. The maximum absolute residual in the algebraic relation stayed at 1.11 × 10⁻¹⁶ in all three runs. These checks measure different things. The gate can satisfy the algebraic constraint to machine precision while its time integration still has a measurable error.

For a gate driven by the adjacent concentrations, see [transport across a nuclear envelope](../../cell-modelling/cell-with-nucleus/README.md).
