# Reversible exchange with a membrane

A chamber starts with one mole dissolved in its interior and none on its four walls. Adsorption transfers material to the membrane, while desorption returns it to the bulk. No material enters or leaves the combined system.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [membrane-exchange.p](membrane-exchange.p). OpenCASCADE and Gmsh mesh a 1 m square with 1 m thickness. The left panel shows the final bulk concentration. The right panel tracks the amount in each compartment and their sum.

## Predict the first transfer and the equilibrium

Bulk concentration u has units of mol/m³. Surface concentration s has units of mol/m². With u evaluated at the wall, the net transfer per area is **0.4u − 0.1s** in mol/(m²·s). The adsorption coefficient is 0.4 m/s and the desorption coefficient is 0.1 per second. A positive rate removes material from the bulk and adds it to the membrane.

- The bulk occupies 1 m³ and the walls span 4 m². Initially u = 1 and s = 0, so the walls take up **1.6 mol/s**.
- At uniform equilibrium the net transfer vanishes. In numerical SI values, s = 4u and u + 4s = 1. The bulk retains **1/17 mol** and the walls hold **16/17 mol**.

The run covers the first second of this approach to equilibrium. Diffusion acts in the bulk at 0.1 m²/s and along the walls at 0.01 m²/s.

## Check the saved states

The study takes 20 steps of 0.05 s. It starts with backward Euler, continues with BDF2 and saves every second step, giving 11 frames including the initial state. At those frames the script checks nonnegative concentrations, opposite signed exchange rates and a combined amount of one mole. The separate balance histories also check each compartment's discrete equation.

The `stored` columns integrate concentration over volume and area respectively. Adding those amounts gives moles. Adding the two concentration values directly would mix units.

Compare with [diffusion along a coating](../surface-diffusion/README.md), where the bulk and surface exchange no material.
