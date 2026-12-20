# A resistor warming under fixed voltage

This insulated resistor heats itself under a fixed 2 V bias. The temperature rise reduces conductivity, which lowers the electrical power delivered to the cube.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [temperature-dependent-resistor.p](temperature-dependent-resistor.p).

## Derive an independent solution

The cube has unit dimensions and starts at 300 K. The initial conductivity is 1 S/m. The potential remains 2(1 − x) V as the material warms uniformly. At a temperature rise θ, conductivity falls to 1/(1 + 0.1θ) S/m.

With the chosen volumetric heat capacity of 1 J/(m³·K), the energy balance gives

```text
(1 + 0.1θ) dθ/dt = 4
θ(t) = 10 (sqrt(1 + 0.8t) − 1)
I(t) = 2 / sqrt(1 + 0.8t)
```

At 2 s expect **6.125 K** of warming and **1.240 A** of current. The parameters are scaled for the analytical test.

## Inspect the coupling

The potential is quasi-static. The heat field carries storage and uses BDF2 after startup. The two `mpcouple` declarations describe Joule heating and the return dependence of conductivity on temperature. The plot compares warming with the 8 K rise predicted at constant conductivity. The script also checks the analytical profile at every saved time and compares final Joule heating with terminal power.

For a stationary comparison of two nonlinear solver strategies, see [electrothermal feedback](../electrothermal-feedback/README.md).
