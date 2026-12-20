# Buoyancy in a side-heated cavity

Close the feedback loop between heat and flow. The fluid rises near the hot wall and falls near the cold wall. Advection redistributes heat and the temperature field changes the buoyancy force.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [natural-convection-cavity.p](natural-convection-cavity.p) with **Run File**.

## Compare with pure conduction

The unit square has a ten-kelvin temperature difference. The kinematic viscosity and thermal diffusivity are each 0.01 m²/s. With the prescribed gravity magnitude and expansion coefficient, the Rayleigh number is $10(0.001)(10)/(0.01)^2=1000$.

The still-fluid line connects the two wall temperatures. At three quarters of the cavity height the circulating fluid brings hotter material to the centre. Check the signs of vertical velocity on opposite sides. Refine the mesh to assess the boundary layers.
