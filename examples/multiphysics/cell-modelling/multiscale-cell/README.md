# Fast gates and slow transport in a three-dimensional cell

Couple two three-dimensional concentration fields to a rapidly opening gate on an internal surface. The gate responds over milliseconds, while uptake into the inner volume continues over seconds.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [multiscale-cell.p](multiscale-cell.p) and choose **Run File**.

## Build the compartments

The nucleus is an offset sphere inside a larger spherical cell. Fragmenting the two bodies gives a shared, conforming envelope. The script identifies the smaller region by its geometric extent. This avoids assuming fixed CAD tag numbers.

The cytoplasm starts with a concentration gradient, and the nucleus starts empty. Each surface point passes a flux of $0.04g(u-v)$ from the cytoplasm to the nucleus. Both concentrations respond to the same flux with opposite signs.

## Test both scales

The gate relaxes to a spatially varying opening fraction with time constant 0.01 s. Starting from zero, its exact value at a surface point with coordinate $x$ is

$$
g(x,t)=(0.5+0.4x)(1-e^{-100t}).
$$

The script checks the gate at every vertex and saved time. It separately checks the sum of the two tracer inventories and the cancellation of interface fluxes. The left panel shows the gate on the envelope. The right panel shows the compartment means. Because the volumes differ, the amounts must be added before taking any average.

## Check time accuracy without changing the mesh

Vary `rtol` and use `atol` values equal to 1% of `rtol` for each concentration and 0.1% for the gate. Keep the reporting times fixed. A reference run on a mesh with 108 vertices, 326 tetrahedra and 34 envelope triangles gave the following results.

| Relative tolerance | Accepted steps | Maximum gate error | Mean nuclear concentration at 4 s (mol/m³) |
| ---: | ---: | ---: | ---: |
| 1e-4 | 101 | 1.18e-4 | 0.395548743 |
| 1e-5 | 136 | 1.10e-5 | 0.395548271 |
| 1e-6 | 168 | 7.89e-7 | 0.395548255 |
| 1e-7 | 225 | 9.50e-8 | 0.395548260 |

The peak gate error falls as the solver takes more steps. The final mean changes by less than 2e-8 mol/m³ between the two tightest settings. This comparison tests temporal accuracy on one mesh. Mesh refinement requires a separate study, and the step count can vary across builds.

The geometry and rates are illustrative. This example tests numerical coupling and conservation. See [transport through a nuclear envelope](../cell-with-nucleus/README.md) for a gate controlled by the concentrations.
