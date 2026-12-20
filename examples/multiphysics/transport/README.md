[Multiphysics Modelling](../README.md) / Transport and reactions

# Transport and reactions

Track mass across a volume, a coating or a shared interface. Check how diffusion, reactions and reversible binding affect the total amount.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. The project guide gives the assumptions and the numerical checks.

| Project | What to check |
| --- | --- |
| [Nonlinear diffusion with an exact solution](nonlinear-diffusion/) | The nodal solution is 1 + x. Boundary supplies of −1 and 4 balance a −3 volume integral. |
| [Two species with conservative exchange](coupled-reaction-diffusion/) | The concentrations sum to 1 and the integrated transfer approaches 0.861057 m³/s. |
| [Time-dependent reaction and step refinement](transient-reaction/) | The BDF2 error falls about fourfold on halving the step. |
| [Fast conversion and slow diffusion](stiff-reaction-diffusion/) | The total amount of three species stays constant as fast and slow reactions proceed. |
| [Diffusion between two compartments](two-compartment-diffusion/) | The two amounts sum to one mole at every saved time. |
| [Diffusion along a coating](surface-diffusion/) | A coating on the top of a cube smooths while its total amount stays constant. |
| [Diffusion and reversible binding on a surface](bulk-surface-diffusion/) | Compare dissolved and bound amounts. |
| [Reversible exchange with a membrane](membrane-exchange/) | The two amounts sum to one mole throughout adsorption. |
| [Selective transport through a gated membrane](selective-membrane/) | Check the opening law against 1 − exp(−2t) and compare uptake of two solutes. |
| [Reaction on an internal catalyst](catalytic-interface/) | Include the bound intermediate when adding the substrate and product inventories. |
| [Uptake in a core-shell particle](core-shell-particle/) | A time-dependent concentration at the outer surface drives uptake into the coating and core. |
| [Exothermic conversion in a sealed chamber](reactive-chamber/) | Reaction heat changes the rate of conversion from A to B. |
