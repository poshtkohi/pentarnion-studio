# Nonuniform Joule heating in a two-layer strip

A 3 V supply drives the same current through two layers with different electrical conductivities. The first layer releases twice as much heat per unit volume. The temperature peaks inside that layer.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [nonuniform-joule.p](nonuniform-joule.p). OpenCASCADE and Gmsh divide the 2 m by 1 m strip into two equal regions with a conforming interface. The model thickness is 1 m. Both ends stay at 300 K and both layers conduct heat at 1 W/(m·K).

## Predict the power in each half

The 1 m² cross-section gives a series resistance of 1 + 0.5 = 1.5 Ω. The current is 2 A and the current density J is 2 A/m² throughout the strip. The local heating rate is J²/σ, where σ is electrical conductivity.

| Layer | σ (S/m) | Voltage drop (V) | Heating (W/m³) |
| --- | ---: | ---: | ---: |
| Left | 1 | 2 | 4 |
| Right | 2 | 1 | 2 |

The `one_way` study solves for V first. The Joule coupling transfers the local heating rate to T in each triangle. The script checks both rates and compares three power measurements. The terminals deliver **6 W**, the heat sources integrate to **6 W**, and the ends remove **6 W**.

## Locate the hot spot

For x in metres, the temperature rise above 300 K is

```text
0 ≤ x ≤ 1      3.5x − 2x²
1 ≤ x ≤ 2      1 + 1.5x − x²
```

The maximum is **301.53125 K at x = 0.875 m**. Replacing the local heating by its average of 3 W/m³ would preserve the total power and move the predicted maximum to x = 1 m. The script checks the temperature at every mesh node against the piecewise profile.

Continue with [electrothermal feedback](../electrothermal-feedback/README.md) to let heating change the electrical conductivity.
