# One balance law in general and coefficient form

Choose the mathematical notation that fits the problem. Two fields on the same mesh express a single balance law in different ways. The script compares their nodal values, fluxes and integrated sources.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [general-and-coefficient-pde.p](general-and-coefficient-pde.p).

## Translate the equation

The general form is **div F = S**. Its source S may depend on position, the field and its gradient. In coefficient form the same equation is

```text
div(−c grad v − αv + γ) + β · grad v + av = f.
```

In this example c = 1 + x, α = (0.5, 0), γ = (0.25x, 0), β = (0.75, 0), a = 1.5 and f = 1 + 1.5x. Both fields are dimensionless and use coherent SI coefficients. Moving the last two terms to the right gives the general-form source.

## Check the answer

Substitute **1 + x** for either field. The axial flux becomes −1.5 − 1.25x and its derivative is −1.25. The source has the same value. The prescribed end values agree with this profile and its normal flux vanishes at the top and bottom.

The left panel shows the coefficient-form field. The right panel separates the diffusive part of the axial flux from the additive part evaluated with the sampled general-form field. The assertions independently compare the fluxes returned by the two formulations on every triangle.
