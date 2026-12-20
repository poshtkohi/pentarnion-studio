[Multiphysics Modelling](../README.md) / Membrane dynamics

# Membrane dynamics

Begin with passive charging, then compare voltage clamp, channel kinetics and action potentials.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. The project guide gives the assumptions and the numerical checks.

| Project | What to check |
| --- | --- |
| [Passive membrane charging](membrane-passive/) | Compare two RC time constants. |
| [Voltage clamp and ionic currents](membrane-voltage-clamp/) | Separate capacitive and ionic currents. |
| [Hodgkin-Huxley action potential](membrane-action-potential/) | Count spikes. |
| [Three-state membrane channel](membrane-markov/) | Check probability conservation. |
| [Opening and closing a gate under voltage clamp](voltage-clamp-membrane/) | Check the instantaneous voltage jump and the slower response of the gate. |
| [Current through a voltage-gated membrane](voltage-gated-membrane/) | The voltage jump drives the opening fraction and the gate changes the current. |
| [Charging a membrane with algebraic bulk potentials](membrane-dae/) | Compare charging with the discrete recurrence. |
