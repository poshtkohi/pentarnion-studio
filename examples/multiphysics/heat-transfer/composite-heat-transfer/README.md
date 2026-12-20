# Heat through a composite wall with convective cooling

A heater keeps the inside of a two-layer wall at 335 K. Outside, heat passes into a 300 K fluid. How hot is the exposed face?

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [composite-heat-transfer.p](composite-heat-transfer.p).

## Predict the temperature

The two blocks share a 1 m² face. A single `heat_transfer` field enforces continuity of temperature across the joint. Conductivity changes from 4 to 1 W/(m·K). The outside Robin condition uses a heat transfer coefficient of 2 W/(m²·K).

| Part | Resistance (K/W) | Temperature drop (K) |
| --- | ---: | ---: |
| Lining | 0.25 | 5 |
| Insulation | 1.00 | 20 |
| Fluid film | 0.50 | 10 |

The 35 K difference drives **20 W**. The lining ends at **330 K**, and the exposed face reaches **310 K**. The film contributes resistance through the boundary condition, so the plotted solid ends at 310 K.

## Read the plots

The field on the left covers both materials. The centreline on the right steepens where the conductivity decreases. `mptrace` checks every node on the joint and exposed face. `mpflux` checks the heat rate at each end with the outward sign convention.

For distinct temperatures on opposite sides of an interface, see [thermal contact](../thermal-contact/README.md).
