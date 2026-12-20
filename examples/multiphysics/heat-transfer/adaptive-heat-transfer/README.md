# Adaptive heat transfer in a cooling strip

Follow the temperature of a strip as the applied heat flux decays. Compare five requested snapshots with the internal time steps that the BDF solver accepts.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-heat-transfer.p](adaptive-heat-transfer.p) and choose **Run File**.

## Why this test isolates time integration

The unit square has unit thickness, conductivity and volumetric heat capacity in SI units. A sink removes heat at a rate of $3(T-300)$ per unit volume. The left edge is held at 300 K. The right edge receives a flux of $8e^{-3t}$ W/m². Both horizontal edges are insulated.

The exact temperature in kelvin is

$$
T(x,t)=300+8x e^{-3t}.
$$

The profile is affine in space, so the linear finite elements can represent it exactly. This makes time integration error easy to measure on a coarse mesh.

## Read the result

The left panel shows the temperature at 0.3 s. The right panel comes from `mpplot(sol,options(quantity="timestep"))`. Each point represents an accepted step. Strict output times can shorten some steps near the requested frames.

The script checks every node at all five times. It also checks that the solver took more steps than there are output intervals, that the step size changed and that the configured maximum held. Tighten `rtol` and repeat the run to compare the reported discrepancy and step count.

See also [stationary initial data](../../study-controls/stationary-to-transient/README.md).
