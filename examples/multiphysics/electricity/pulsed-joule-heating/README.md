# Heating a conductor with voltage pulses

Apply three square voltage pulses to an insulated conducting cube. The electrical field changes immediately at each switch, while the temperature remains continuous.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [pulsed-joule-heating.p](pulsed-joule-heating.p) and choose **Run File**.

## Define the pulse train

Two `mpevent` declarations update the same voltage parameter. The first switches on at 0.1 s and the second switches off at 0.25 s. Both repeat every 0.4 s.

| Pulse | On (s) | Off (s) | Cumulative heat (J) |
| --- | --- | --- | --- |
| 1 | 0.10 | 0.25 | 1.2 |
| 2 | 0.50 | 0.65 | 2.4 |
| 3 | 0.90 | 1.05 | 3.6 |

## Check the energy

At 2 V across 1 m the electric field has magnitude 2 V/m. A conductivity of 2 S/m gives a current density of 4 A/m². With unit cross-sectional area the input is 8 W. Each 0.15 s pulse therefore adds 1.2 J.

The cube has a total heat capacity of 1 J/K. The right panel should show three rises separated by plateaus. The script checks all six switch times, the spatial voltage distribution at 0.15 s and each plateau. The final power is zero, though the cube retains 3.6 J of added heat.

See also [automatic temperature cutoff](../../study-controls/threshold-controlled-heater/README.md).
