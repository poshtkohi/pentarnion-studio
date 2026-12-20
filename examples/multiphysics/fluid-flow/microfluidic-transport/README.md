# Flow and electric drift in a microchannel

A prescribed flow carries solute along a channel. A voltage gradient drives migration in the opposite direction. The two effects compete with diffusion.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [microfluidic-transport.p](microfluidic-transport.p).

## Predict the axial profile

The 200 µm channel has a square 100 µm by 100 µm cross-section. A 1 V increase along its length gives a constant potential gradient of 5000 V/m. The signed mobility of 4 × 10⁻⁹ m²/(V·s) gives a drift velocity of −20 µm/s. The imposed flow is 40 µm/s, leaving a net transport velocity of 20 µm/s.

With diffusivity 10⁻⁹ m²/s the Péclet number is 4. At a fractional distance s along the channel, the concentration in mol/m³ is

```text
c(s) = (1 − exp(4(s − 1))) / (1 − exp(−4)).
```

The script compares this prediction with 41 probes. The outlet is held at zero concentration. The reservoirs maintain the boundary values while approximately **203.73 fmol/s** passes through the channel.

## Interpret the plots

The right panel compares the computed profile with a reference for flow alone, where the Péclet number is 8. Electric drift lowers the net speed and broadens the outlet layer. The mesh and selection boxes use micrometres, while the physical coefficients and probe positions use SI.

The model prescribes the fluid velocity and solves a charge-free electrostatic potential. It neglects feedback from the transported solute to the electric field. The small absolute tolerance resolves the very small molar flow rate.
