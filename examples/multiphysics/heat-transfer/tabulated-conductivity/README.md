# Heating with tabulated thermal conductivity

Open [project.pprj](project.pprj) in Pentarnion Studio and run [tabulated-conductivity.p](tabulated-conductivity.p).

A strip has end temperatures of 300 K and 340 K. Conductivity peaks at 320 K. The solver interpolates the property at the local temperature during Newton iteration and includes its derivative in the tangent.

## Read the table

| Temperature (K) | Conductivity (mW/(m K)) |
| ---: | ---: |
| 300 | 1000 |
| 320 | 3000 |
| 340 | 1000 |

The property declaration converts milliwatts to watts. The `pchip` interpolant follows each monotone interval without overshooting the central maximum. Constant extrapolation keeps trial evaluations outside the table bounded.

## Check the solution independently

For these equally spaced symmetric samples, the two cubic Hermite pieces reduce to one quadratic, $k(T)=3-(T-320)^2/200$ in SI units. For the linear profile $T=300+40x$, differentiation gives $-\nabla\cdot(k\nabla T)=640x-320$. This is precisely the distributed source in the script.

The left panel displays the computed temperature. The right panel applies the independent quadratic to the computed centreline values. The profile peaks halfway along the strip. Changing the table or interpolation rule changes the manufactured problem, so revise the reference and its checks at the same time.
