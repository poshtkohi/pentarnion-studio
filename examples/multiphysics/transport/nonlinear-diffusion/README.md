# Nonlinear diffusion with a known profile

A dimensionless field rises from 1 to 2 across a square film. The diffusivity increases from 1 to 4 m²/s, so a constant field gradient produces a changing flux. A distributed sink removes the difference.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [nonlinear-diffusion.p](nonlinear-diffusion.p). OpenCASCADE and Gmsh create the triangular mesh. The square is 1 m on each side with a thickness of 1 m. Both horizontal edges are insulated.

## Predict the balance

Write x as its numerical value in metres. For the profile **u = 1 + x**, the gradient in the x direction is 1 per metre. With diffusivity u² in m²/s, the x flux is −(1 + x)² m/s. Its derivative is −2u per second, exactly the source supplied to `mpequation`.

| Contribution | Signed supply (m³/s) |
| --- | ---: |
| Left edge | −1 |
| Right edge | +4 |
| Integrated source | −3 |
| Sum | 0 |

Positive boundary supplies enter the film. The script sums the nodal reactions on each end and checks all three contributions separately.

## Check the cell averages

The nonlinear solve starts at 1.5 in the interior. The exact profile fits the linear elements, while its flux is quadratic. For a triangle with exact corner values a, b and c, the mean of u² is **(a² + b² + c² + ab + bc + ca) / 6**. The script compares the reported flux against this mean and checks the reported source against −2(a + b + c) / 3. A flux sampled only at the centroid would give a different answer.

Compare the [two reacting fields](../coupled-reaction-diffusion/README.md) to see how an equation can depend on another unknown.
