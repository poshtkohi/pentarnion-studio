# Concentric spherical layers

A heated spherical core is surrounded by two coatings. This project builds a full three-region tetrahedral mesh and a separate stepped cutaway that reveals each layer.

![Stepped cutaway of a spherical core and two coatings](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [multilayer-spherical-domain.p](multilayer-spherical-domain.p). Use a build with OpenCASCADE and Gmsh.

## Inspect the geometry

| Layer | Radial extent | Fraction visible in the cutaway |
| --- | --- | ---: |
| Core | 0 to 2 mm | 100% |
| Middle coating | 2 to 3.5 mm | 75% |
| Outer coating | 3.5 to 5 mm | 50% |

In the intact model, two calls to `cadfragment` retain both internal interfaces. The script checks three regions, two interface groups and the total volume of about **523.60 mm³**. Inspect `regions` and `shared` for group counts and spatial bounds. The original mesh remains available as `grid`.

For the displayed model, the script first removes the inner material from each shell. It then cuts away different angular sectors and joins the remaining pieces at shared interfaces. The expected cutaway volume is **315.08 mm³**. Both mesh volumes must agree with their CAD counterparts within 3%.

## Estimate the core surface temperature

For steady radial conduction through an intact spherical shell with inner and outer radii $r_1$ and $r_2$ in metres and conductivity $k$, the thermal resistance is

$$
R=\frac{1}{4\pi k}\left(\frac{1}{r_1}-\frac{1}{r_2}\right).
$$

The script adds both shell resistances, assumes perfect contact, and multiplies the total by 0.1 W. With an outer surface held at 293.15 K, the core surface reaches about **296.90 K**. This is an analytic estimate for the intact system. The cutaway is for visual inspection only.

Double `k_middle` to see how much the middle coating contributes to the temperature rise. The geometry and its mesh are independent of conductivity.

[Geometry and Meshing guide](../../../docs/geometry-and-meshing.md)
