# Diffusion between two compartments

Two sealed compartments start with one mole on the left and none on the right. A permeable wall lets a tracer move down its concentration gradient. The two sides need not have the same concentration at the wall.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [two-compartment-diffusion.p](two-compartment-diffusion.p). The left panel displays the receiving compartment at 1 s. The right panel tracks the amounts on both sides.

## Predict the transfer

The planar mesh represents a slab 1 m thick. Each compartment occupies 1 m³ and the joint has area 1 m². The tracer diffusivity is 0.3 m²/s in both compartments. At the wall the normal transfer rate per area is

```text
J = P (u − v),    P = 0.25 m/s
```

Here u and v are the concentrations immediately to the left and right of the wall. The initial total transfer is **0.25 mol/s**. As the receiving side fills, the concentration difference shrinks. At equilibrium each side holds half a mole. One second captures only part of this approach.

## Check an independent reference

Symmetry gives v(2 − x,t) = 1 − u(x,t) for the numerical concentrations. On the left interval the function u − 0.5 has zero slope at x = 0. At x = 1 the outward flux is 2P(u − 0.5). A cosine expansion therefore gives the receiving amount at time t in seconds.

```text
k tan(k) = 2P/D,   jπ < k < jπ + π/2,    j = 0, 1, ...
M(t) = 0.5 − sum [(sin(k)/k)² exp(−D k² t) / (1 + sin(2k)/(2k))]
```

The sum spans the positive roots. The script bisects the first five intervals. At t = 1 s, the first discarded exponential is below 10⁻³² and the prediction is **0.144625 mol**. This comparison can detect an incorrect transfer rate even if the total amount is conserved.

## Inspect the balance

- `mpparameter` assigns the permeability its SI unit. The transfer law sees the values on both sides of each interface edge.
- `stored` integrates concentration over each compartment. The sum should stay at one mole, and the signed exchange rates should cancel at every saved time.
- `mpjump` returns the left concentration minus the right concentration at matching interface points. The final jump remains positive. `mpbalance` also checks the signed discrete defect for each field.

### Refine the mesh

Set `step=0.0125` and `save_every=8` together so the script still saves 11 frames. Vary the target size in `cadmesh`. The reference stays fixed at 0.144624541 mol. A Windows Release run gave the following results.

| Target size (m) | Receiver at 1 s (mol) | Absolute error (mol) |
| ---: | ---: | ---: |
| 0.14 | 0.14496655 | 3.42 × 10⁻⁴ |
| 0.10 | 0.14482280 | 1.98 × 10⁻⁴ |
| 0.07 | 0.14471934 | 9.48 × 10⁻⁵ |

All three meshes conserved the total to within 2 × 10⁻¹⁶ mol at saved times. The amount reaching the receiver gives a more sensitive check of mesh resolution. Exact values can vary with the triangulation.

Try a smaller positive permeability and compare the amount transferred in the first second. For a permeability controlled by a local state, see the [selective membrane](../selective-membrane/README.md).
