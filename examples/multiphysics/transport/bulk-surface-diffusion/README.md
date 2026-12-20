# Diffusion and reversible binding on a surface

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [bulk-surface-diffusion.p](bulk-surface-diffusion.p).

A dissolved tracer spreads through a closed chamber while some of it binds to the top wall. The bound tracer diffuses along that wall and can return to the liquid. Both fields advance in one implicit solve.

## Follow one flux

The bulk concentration $c$ has units of mol/m³. The surface density $s$ has units of mol/m². The exchange flux into the wall is $J=0.2c-0.05s$ in mol/(m² s). In the weak residual the same flux enters the bulk row with a positive sign and the surface row with a negative sign. On this horizontal wall the tangential gradient selects the x derivative.

Integrating the two fields on their respective supports gives the total amount

$$
N(t)=\int_\Omega c\,d\Omega + \int_\Gamma s\,d\Gamma .
$$

Unit depth is included in both measures. No material enters or leaves through the other walls.

## Read the result

The left panel shows the final dissolved concentration. The region near the binding wall becomes depleted. In the right panel the bulk amount decreases as the wall inventory grows. The sum stays at the amount of the initially discretised field. A constant total tests the balance of the exchange terms. Refine the mesh and time grid separately to check the concentration profile.
