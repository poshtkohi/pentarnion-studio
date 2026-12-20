[Multiphysics Modelling](../README.md) / Electricity and Joule heating

# Electricity and Joule heating

Follow charge and current through a conductor or dielectric. Couple electrical losses to temperature and check the power balance.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. The project guide gives the assumptions and the numerical checks.

| Project | What to check |
| --- | --- |
| [Steady current through a conducting block](conducting-block/) | 5 mA at 1 V, equivalent to 200 ohms. |
| [Current across three conducting layers](multilayer-conductor/) | A 5 V bias across three layers and two contacts gives 2 A. |
| [Charge and capacitance of a parallel-plate capacitor](plate-capacitor/) | Recover electrode charge from the displacement flux. |
| [Joule heating in a uniform strip](joule-heating/) | A 2 V uniform strip transfers 0.02 W to a thermal study. Its analytical midpoint temperature is 302.5 K. |
| [Local heating in a two-layer conductor](nonuniform-joule/) | 4 and 2 W/m³ in equal volumes give 6 W. The hottest point is at x = 0.875 m. |
| [Joule heating in a bent busbar](joule-busbar/) | Compare terminal power with heat removed from an L-shaped conductor. |
| [A resistor warming under fixed voltage](temperature-dependent-resistor/) | At fixed voltage the current falls as the resistance rises. |
| [Bulk and contact heating in a three-layer conductor](resistive-contact-heating/) | A 5 V supply gives 7 W in the solids and 3 W at the two joints. |
| [Temperature-dependent conductivity in a 3D block](electrothermal-feedback/) | A 4 V bias gives an analytical current of 1.973956 A and a peak temperature of 301.9804 K. |
| [Heating a conductor with voltage pulses](pulsed-joule-heating/) | Each 2 V pulse dissipates 8 W while the supply is on. |
