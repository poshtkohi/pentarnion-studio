# Quaternion rotation across two coupled regions

Two regions exchange a quaternion-valued field while it diffuses and rotates. Can the numerical method preserve multiplication order when the two fields use different local node numbers?

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [quaternion-subdomains.p](quaternion-subdomains.p).

## Set the product order

The coordinates are **1, i, j, k** in the Hamilton basis. Each field has four coordinates, indexed from one in `mpequation`. The source laws explicitly encode multiplication on the left by n = (i + j + k)/√3. The algebra name on the field records the basis identity. The script supplies the coordinate source laws.

The exterior is sealed. Each interface flux is proportional to one coordinate jump. The corresponding amounts leave and enter the adjacent fields with opposite signs. The script checks this cancellation at every saved time.

## Predict the orbit

Initially the left unit volume contains j and the right volume is empty. Let M be the sum of both spatial integrals. Diffusion and contact transfer cancel after integration, leaving dM/dt = nM and M(0) = j. Since n² = −1,

```text
M(t) = (cos(t) + n sin(t)) j
     = (−s, −s, cos(t), s),    s = sin(t)/sqrt(3).
```

The reference uses Studio’s built-in quaternion product to evaluate the first line directly at every saved time. `coeff` starts at 0 for the scalar coordinate. Right multiplication would reverse the signs of the i and k coordinates and fail the comparison.

## Read the plots

The first panel shows the j coordinate in the receiving region. The second follows the three imaginary coordinates integrated over both regions. The scalar coordinate coincides with the i coordinate in this experiment. The script compares **all four** with the exact orbit.

## Refine the time step

Keep the mesh unchanged. Halve the BDF2 step and double `save_every` to compare the same 21 output times. These local Windows runs measure the maximum absolute coordinate error over the saved orbit.

| Step (s) | Save every | Maximum error (m³) |
| ---: | ---: | ---: |
| 0.025 | 2 | 4.593 × 10⁻⁴ |
| 0.0125 | 4 | 1.162 × 10⁻⁴ |
| 0.00625 | 8 | 2.923 × 10⁻⁵ |

Each halving reduces the error by approximately a factor of four. The sum of each pair of signed transfer rates was zero at every saved time.

For a scalar comparison with an independent spatial reference, see [two-compartment diffusion](../../transport/two-compartment-diffusion/README.md).
