# Bulk and contact heating in a three-layer conductor

A 5 V supply drives 2 A through three metals in series. Two thin electrical contacts account for 30% of the heat. Can the model put those 3 W in the right places and recover all 10 W at the cooled ends?

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [resistive-contact-heating.p](resistive-contact-heating.p).

## Account for every watt

The materials are unit cubes with thermal conductivity 1 W/(m·K). Each cube has its own electric potential. The transfer law at a joint is current density equal to conductance per area times the voltage jump.

| Element | Resistance (Ω) | Voltage drop (V) | Power (W) |
| --- | ---: | ---: | ---: |
| Left metal | 0.50 | 1.0 | 2 |
| First contact | 0.25 | 0.5 | 1 |
| Centre metal | 1.00 | 2.0 | 4 |
| Second contact | 0.50 | 1.0 | 2 |
| Right metal | 0.25 | 0.5 | 1 |
| **Total** | **2.50** | **5.0** | **10** |

All three `joule_heating` rules feed the same temperature field. Expect `joule_bulk` = 7 W, `joule_contact` = 3 W and `joule_power` = 10 W. The contacts are already included. Adding another heat source there would count the same losses twice.

## Locate the heat

Both ends are held at 300 K. A watt generated at position x sends (3 − x)/3 watts left and x/3 watts right. Integrating the uniform layer sources and adding the contact loads gives **31/6 W left** and **29/6 W right**. This test catches a misplaced source even when the total power agrees.

The graph compares the computed centreline with the piecewise quadratic reference. Each contact changes the temperature slope abruptly. The temperature itself remains continuous because all three cubes share a thermal field.

## Refine the mesh

Change the target size in `cadmesh` and compare the maximum discrepancy across the 25 centreline probes. All three local Windows runs gave 7 W in the bulk and 3 W at the joints.

| Target size (m) | Maximum sampled error (K) |
| ---: | ---: |
| 0.30 | 0.1089 |
| 0.24 | 0.0547 |
| 0.20 | 0.0453 |

The balanced totals and the pointwise temperature errors measure different properties of the solution. The temperature errors depend on the triangulation.

For the electrical calculation alone, see [current across three conducting layers](../multilayer-conductor/README.md).
