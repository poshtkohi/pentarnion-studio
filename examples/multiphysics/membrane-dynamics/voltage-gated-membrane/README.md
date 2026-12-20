# Current through a voltage-gated membrane

The potential difference across a membrane opens a gate. As conductance increases, more current passes and the voltage drop decreases. The voltage is recomputed on both sides at each time step.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [voltage-gated-membrane.p](voltage-gated-membrane.p).

## Start in electrical equilibrium

Each block has a resistance of 0.5 Ω. Initially the membrane has a conductance of 0.2 S and hence a resistance of 5 Ω. A 1 V source drives 1/6 A. The initial field in each compartment gives exactly that current.

A dimensionless gate g lives on the internal interface. The membrane has unit area and total conductance G = 0.2 + 0.8g in siemens. The contact drop in volts is 1/(1 + G) and the current in amperes is G/(1 + G), with G expressed numerically in siemens. Their sum in the indicated units is one. The plot scales each by 1 V or 1 A.

## Check the feedback

The opening term is proportional to the voltage drop times the closed fraction. The closing term is proportional to the open fraction. At steady state the gate satisfies 0.8g² + 2.2g − 1 = 0. The script compares the numerical state with the positive root and checks the two electrical balances at every saved time.

The gate carries the time derivative. The electrical fields remain quasi-static. This scaled demonstration omits membrane capacitance and uses illustrative rates. See [selective membrane](../../transport/selective-membrane/README.md) for a gate coupled to two solutes.
