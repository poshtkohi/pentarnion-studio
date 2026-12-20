# Charge and capacitance of a parallel-plate capacitor

Two square plates are separated by a homogeneous dielectric. Determine the charge on each electrode and the energy stored at 20 V.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [plate-capacitor.p](plate-capacitor.p).

## Predict the result

The side walls prevent normal electric displacement and suppress fringing. Potential drops linearly over the 4 mm gap. The permittivity is 1.77 × 10⁻¹¹ F/m and the plate area is 10⁻⁴ m². The ideal plate formulas give

| Quantity | Expression | Prediction |
| --- | --- | ---: |
| Field magnitude | Voltage / separation | 5000 V/m |
| Capacitance | Permittivity × area / separation | 0.4425 pF |
| Positive charge | Capacitance × voltage | 8.85 pC |
| Stored energy | ½ × charge × voltage | 88.5 pJ |

## Check the signs and units

`mpflux` uses the dielectric's outward normal. Electric displacement enters at the positive plate, so the script reverses the sign there. The opposite plate provides a second measurement of charge magnitude. A third check computes energy from voltage and the nodal reactions. The absolute tolerance is chosen for charges measured in picocoulombs.

The colour plot shows the 20 V solution. The curve uses its capacitance to predict the energy at lower voltages. This scaling assumes constant permittivity.
