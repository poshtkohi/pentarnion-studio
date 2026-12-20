# Two temperatures at a thermal interface

A thin thermal resistance separates a heat-generating layer from a passive layer. The mesh must preserve two different temperatures at the same physical interface.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [multilayer-interface-refinement.p](multilayer-interface-refinement.p) and choose **Run File**.

## Check the interface law

Each layer is 1 m wide. The left side has conductivity 1 W/(m·K) and a heat source of 4 W/m³. The right side has conductivity 2 W/(m·K). With outside temperatures of 333 K and 300 K, the steady profiles are

$$
T_a(x)=333-6x-2x^2,\qquad T_b(x)=310-5x.
$$

At $x=1$ the first trace is 325 K and the second is 305 K. The contact conductance of 0.5 W/(m²·K) carries 10 W/m² from left to right. The analytical temperature jump is 20 K.

## Separate the traces

Use `mptransfer` to couple the fields and `mpjump` to compare corresponding points on the refined interface. The left panel shows the temperature of the heated layer. The right panel deliberately draws two lines, each ending at its own trace. The script verifies the jump, both signed heat balances and the volume of each region.

Related project · [Joule heating in a graded sheet](../adaptive-joule-heating/README.md)
