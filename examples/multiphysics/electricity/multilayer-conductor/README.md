# Current across three conducting layers

A 5 V supply drives current through three conductors and two resistive contacts. The current is continuous across each contact, while the voltage drops abruptly.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [multilayer-conductor.p](multilayer-conductor.p). The first panel shows the middle conducting layer. The profile in the second panel visits both sides of each contact in sequence.

## Work out the circuit equivalent

Each layer has length 1 m and cross-section 1 m². Interfaces transfer current per area at a rate equal to their conductance per area times the local voltage jump. The outer faces away from the terminals are insulated.

| Element from left to right | Material or interface data | Resistance (Ω) | Drop (V) |
| --- | --- | ---: | ---: |
| Left conductor | 2 S/m | 0.50 | 1.0 |
| First contact | 4 S/m² | 0.25 | 0.5 |
| Middle conductor | 1 S/m | 1.00 | 2.0 |
| Second contact | 2 S/m² | 0.50 | 1.0 |
| Right conductor | 4 S/m | 0.25 | 0.5 |

The total resistance is **2.5 Ω**, so the predicted current is **2 A**. Linear finite elements can represent the exact piecewise linear profile on these planar regions.

## Check flux and voltage separately

`mpflux` integrates the outward current density through the requested face. At the first joint the left conductor gives +2 A and the middle conductor gives −2 A because their outward normals point in opposite directions.

`mptrace` reads each field at its side of the joint. `mpjump` takes the first trace minus the second and checks both voltage drops over the whole contact. The four traces and two terminals should read 5, 4, 3.5, 1.5, 0.5 and 0 V in order. The mean potential of the middle layer is 2.5 V.

See [the composite thermal sphere](../../heat-transfer/composite-thermal-sphere/README.md) for the corresponding heat-transfer law on a curved interface.
