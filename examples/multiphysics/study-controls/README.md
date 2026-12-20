[Multiphysics Modelling](../README.md) / Study controls

# Study controls

Set initial conditions, switch loads at thresholds, continue a parameter sweep or resume a saved study.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. The project guide gives the assumptions and the numerical checks.

| Project | What to check |
| --- | --- |
| [Starting a transient from a stationary temperature field](stationary-to-transient/) | The first transient frame reproduces the nonuniform temperature at shutdown. |
| [Consistent initial values for coupled current and heat](consistent-electrothermal-start/) | Check that the first frame already satisfies the voltage boundary conditions while the strip is at 300 K. |
| [A heater with a temperature cutoff](threshold-controlled-heater/) | The heater turns off at a mean of 305 K despite a nonuniform field. |
| [Thermal conductivity sweep with continuation](conductivity-sweep/) | With 12 W/m² entering the slab, increasing its conductivity reduces the peak temperature. |
| [Nonlinear load continuation](nonlinear-continuation/) | Reuse each equilibrium at the next load. |
| [Saving and resuming a reacting mixture](simulation-restart/) | Compare the resumed solution with an uninterrupted run across two rate changes. |
