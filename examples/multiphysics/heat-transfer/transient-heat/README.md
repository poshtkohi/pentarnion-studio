# Transient heat diffusion in an insulated plate

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [transient-heat.p](transient-heat.p). The two panels use the same temperature scale. The hot side cools and the cold side warms, while no heat crosses the perimeter.

## Predict the temperature

The plate measures 1 m by 1 m, with unit thickness. Its conductivity is 10 W/(m·K) and its volumetric heat capacity is 100 J/(m³·K). Dividing the two gives a thermal diffusivity of 0.1 m²/s. For x in metres and t in seconds, the exact temperature in kelvin is

```text
T(x,t) = 300 + 20 exp(−0.1 π² t) cos(π x)
```

The cosine has zero slope at both ends, and the temperature is independent of y. The profile therefore satisfies the insulation condition on all four sides. After one second the amplitude has fallen from 20 K to about 7.45 K.

## Check two different errors

The solver takes 40 implicit steps of 0.025 s with backward Euler for the first step and BDF2 thereafter. Saving every tenth step gives five frames including both endpoints. `mpplot(sol,options(frame=1))` displays the initial state. `mpplot(sol)` displays the last.

The script checks the largest nodal error against the exact profile, then checks the change in `sol.stored` across all saved times. Conservation alone cannot establish the correct decay rate. Try decreasing the mesh size while keeping the time step fixed, then repeat with a shorter time step. Changing `save_every` only changes the retained history.

See [time-step refinement](../../transport/transient-reaction/README.md) for a test without spatial variation.
