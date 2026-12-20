# Diffusion along a coating

A coating covers only the top face of a 1 m cube. Its concentration starts high at x = 0 and low at x = 1. Diffusion smooths this difference without moving material across the rim or into the bulk.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [surface-diffusion.p](surface-diffusion.p). OpenCASCADE and Gmsh generate tetrahedra. The selection box with both z bounds at 1 m picks the top triangles. The two panels show saved frames at 0 and 1 s on a shared scale of 0.5 to 1.5 mol/m².

## Predict the decay

The surface diffusivity is 0.1 m²/s. The initial cosine has zero normal derivative at x = 0 and x = 1, and the profile is independent of y. It therefore satisfies the no-flux condition on all four edges. With x in metres and t in seconds, the exact concentration in mol/m² is

```text
s(x,t) = 1 + 0.5 exp(−0.1 π² t) cos(π x)
```

At 1 s the amplitude is approximately **0.18635 mol/m²**, down from 0.5 mol/m². The mean concentration remains 1 mol/m². The bulk starts uniformly at 1 mol/m³ and remains unchanged because this model has no exchange law.

## Separate profile error from conservation

The script checks the initial profile, compares each final surface value with the cosine solution and verifies that the last saved column matches the final result. It also checks that every selected point lies on z = 1 m.

The exact initial amount is one mole. The discrete amount is a sum of nodal values weighted by their shares of the triangle areas. It can differ slightly from one mole on an unstructured mesh. Conservation is checked against that discrete initial amount at every saved time. To explore the profile error, refine the target edge length and time step independently.

See [reversible membrane exchange](../membrane-exchange/README.md) for a surface that can gain and lose material through its contact with the bulk.
