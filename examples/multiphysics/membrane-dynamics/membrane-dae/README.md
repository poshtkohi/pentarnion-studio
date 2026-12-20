# Charging a membrane with algebraic bulk potentials

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [membrane-dae.p](membrane-dae.p).

Two conducting slabs supply current to a membrane with capacitance and leakage. The bulk potentials $V_a$ and $V_b$ obey stationary conduction equations at every time. The membrane voltage $V_m$ stores the time history. This combination gives a differential–algebraic equation (DAE).

## Account for the jump

The interface row enforces $V_m=V_a-V_b$ while the two bulk residuals receive opposite membrane currents. The film area is one square metre. The two slabs contribute a total series resistance of one ohm. With a 1 V supply, a 1 F capacitor and a 1 S leak, current conservation gives

$$
\frac{d V_m}{dt}+V_m=1-V_m,\qquad V_m(0)=0.
$$

The bulk potentials start with a continuous linear drop, consistent with zero charge. The exact voltage is $V_m(t)=(1-e^{-2t})/2$. At long times the membrane supports half of the imposed voltage.

## Separate the spatial and temporal checks

The left panel shows the supply-side slab. The right panel compares the interface voltage from backward Euler with the continuous solution. A step of 0.05 s gives the discrete solution $V_m^n=(1-1.1^{-n})/2$. The script checks this recurrence tightly and allows the first-order time error in the comparison with the continuous curve.

The coefficients are illustrative circuit values. The model has no mobile ionic species or active channels.
