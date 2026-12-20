[Multiphysics Modelling](../README.md) / Mesh refinement

# Mesh refinement

Compare local refinement, higher polynomial order and curved geometry by tracking the quantity of interest on successive meshes.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. The project guide gives the assumptions and the numerical checks.

| Project | What to check |
| --- | --- |
| [Heat loss from a perforated plate](adaptive-perforated-plate/) | Track the hot spot as flux jumps guide local refinement near the bore. |
| [Refinement near a re-entrant corner](l-shaped-domain/) | Inspect the gradient near a 270° corner. |
| [Joule heating in a graded sheet](adaptive-joule-heating/) | Compare the coupled thermal field against a cubic profile. |
| [Space charge between capacitor plates](adaptive-capacitor/) | Check the exact mean of 19/3 V and the convergence order on tetrahedra. |
| [Two temperatures at a thermal interface](multilayer-interface-refinement/) | Keep a 20 K temperature jump across a refined interface. |
| [Diffusion and conversion in a sealed chamber](adaptive-reaction-diffusion/) | Check spatial decay and conservation of two species in a sealed chamber. |
| [Radial conduction in a spherical shell](adaptive-spherical-shell/) | Separate finite element error from the effect of faceted walls. |
| [Quadratic temperature in a heated plate](quadratic-heat-transfer/) | Compare the centreline, mean and two outward heat rates with exact values. |
| [Quadratic potential between charged plates](quadratic-capacitor/) | Resolve a quadratic potential inside a charged dielectric. |
| [Linear and quadratic convergence for a smooth source](quadratic-convergence/) | Compare P1, P2 and goal-oriented hp estimates of a mean. |
| [Radial heat flow through a curved spherical shell](curved-spherical-shell/) | Separate geometry error from solution error on concentric spheres. |
| [Axial conduction in a curved cylinder](curved-cylinder/) | Check current against electrode area and conductivity. |
| [Electrothermal feedback in a quadratic sheet](quadratic-joule-heating/) | Measure feedback between the electric field and temperature. |
| [Mixed-order transport with refinement during conversion](mixed-order-reaction-diffusion/) | Follow a conserved amount across two changes of mesh. |
