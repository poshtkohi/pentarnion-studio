# A compliant microchannel floor

How much does a soft lining compress under a known pressure? This example first checks the answer against uniform compression. It then drives flow along the channel and recomputes the load on the moving floor.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [compliant-microchannel.p](compliant-microchannel.p).

## Model

The channel is 1 mm long and 200 μm high. A 100 μm elastic layer lies below it. Both planar components have an out-of-plane thickness of 150 μm. The script gives mesh coordinates in micrometres and probes the reference configuration in metres.

| Part | Model |
|---|---|
| Liquid | Steady Stokes flow, dynamic viscosity 0.01 Pa s |
| Lining | Plane strain, Young’s modulus 10 kPa, zero Poisson ratio |
| Support | Bonded lower face and vertical sliding at the ends |
| Interface | Fluid `base` and solid `top` at the same material position |

## An independent check

At 100 Pa on both ends the liquid is at rest. With zero Poisson ratio the through-thickness strain has magnitude $p/E$. The compression is $ph/E = 1$ μm. The total fluid force acts downwards over the wetted area of 1 mm by 150 μm, giving a vertical component of −15 μN. The script checks both quantities.

## Driven flow

With inlet and outlet pressures of 120 Pa and 80 Pa, the converged pressure and shear loads depend on the deformed channel. Each Aitken iteration moves the fluid mesh, solves the flow and applies the resulting tractions to the lining. The code checks the transfer of force and virtual work.

The left panel shows pressure. The right panel shows the magnitude of the displacement in metres. A factor of 30 magnifies only the displayed shape. The centre probe should still report about 1 μm of compression. To explore compliance, change the elastic modulus in both the material definition and the analytic calculation.
