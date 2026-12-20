# Starting a transient from a stationary temperature field

Find the temperature profile of a sheet under a spatially varying heat source. Switch off the source and reuse the entire equilibrium field as the starting state for the cooling study.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [stationary-to-transient.p](stationary-to-transient.p) and choose **Run File**.

## Connect the studies

The two models share the same mesh, material, field and component. The parameter `heater` controls a source proportional to $1+0.8\cos(\pi x)$. The stationary study sets its amplitude to 10 W/m³. The transient study sets it to zero and passes `initial_solution=steady`.

The left panel shows the computed initial profile. The first transient frame is compared with it node by node. This catches an unintended reset to the uniform 300 K guess.

## Verify the cooling curve

All edges are insulated. Diffusion smooths the profile while a linear sink cools the sheet. Integration over the domain gives an exact prediction for the mean in kelvin,

$$
\overline{T}(t)=300+(\overline{T}(0)-300)e^{-t}.
$$

The script uses the numerical stationary mean in this formula so that the time check is independent of quadrature error in the spatial heater. The right panel compares the edge midpoints with the mean. The two temperatures converge as diffusion removes the gradient.

For a stored simulation that can resume later, see [simulation restart](../simulation-restart/README.md).
