# Quaternion ODE benchmarks

Open `quaternion-ode.pprj` in Pentarnion Studio 0.2 with typed Hamilton initializers and use **Run File** on any of the three scripts. Each script defines its own model and regenerates its compact 300 dpi PNG under `figures/`. The reference tables are read relative to the project. The scripts require no external reference software.

Each right-hand side is declared with `native ode`. The cubic scripts pass the paper’s `A`, `B`, `C` and `D` by name. The sine script uses the rotated axis $I$ and passes the constant `pi_value` explicitly.

| Script | Figure |
| --- | --- |
| [Cubic trigonometric orbit](01-cubic-trigonometric.p) | [quaternion-cubic-trigonometric.png](figures/quaternion-cubic-trigonometric.png) |
| [Cubic elliptic orbit](02-cubic-elliptic.p) | [quaternion-cubic-elliptic.png](figures/quaternion-cubic-elliptic.png) |
| [Resonant quaternion sine orbit](03-quaternion-sine.p) | [quaternion-sine.png](figures/quaternion-sine.png) |

## Windows verification

Both runs use Studio's native explicit Runge–Kutta method (`erk`) with 241 common physical times, including both endpoints. The standard tolerances are `rtol=1e-9` and `atol=1e-11`. The tighter tolerances are `rtol=1e-12` and `atol=1e-14`. The reference period sets the integration endpoint. Errors use the Euclidean norm of the four Hamilton components.

| Benchmark | Reference period | Standard max error | Standard closure | Tighter max error | Tighter closure |
| --- | ---: | ---: | ---: | ---: | ---: |
| Cubic trigonometric | 6.283185307179586 | $4.25232\times10^{-9}$ | $3.21344\times10^{-9}$ | $4.49688\times10^{-12}$ | $4.49670\times10^{-12}$ |
| Cubic elliptic | 0.27537051156579965 | $1.59107\times10^{-8}$ | $1.92804\times10^{-9}$ | $1.64752\times10^{-11}$ | $1.67106\times10^{-12}$ |
| Quaternion sine | 2.6846357385393325 | $8.72356\times10^{-9}$ | $8.72356\times10^{-9}$ | $9.24288\times10^{-12}$ | $9.24372\times10^{-12}$ |

The largest absolute real component in the trigonometric run was $9.56089\times10^{-10}$ at the standard tolerances and $1.29329\times10^{-12}$ at the tighter tolerances. The sine run sampled the meridian returns at rows 1, 81, 161 and 241. At the tighter tolerances, its normalized coordinates in the rotated plane agreed with the expected returns to within $5.1\times10^{-12}$ per coordinate. The norm of the change in $\sin(q)$ between the initial point and half a meridian circuit was about 1.729.

## Independent references

- The trigonometric script evaluates the closed form directly at all output times.
- The elliptic table evaluates the Jacobi formulas with 70 decimal digits and inverts the time map at each sample. Rounding to the exported physical times and coordinates contributes less than $2\times10^{-15}$ per component. The [elliptic reference notes](reference/elliptic-reference.md) give the generation command and convention for the modulus.
- The sine table uses quadrature on the connected oval, with an endpoint substitution for the square-root singularities. The generator refines the quadrature and independently compares it with coordinate integration. The latter check agreed within $4.5\times10^{-14}$ per component on the shared grid. These checks put the estimated reference uncertainty at about $10^{-13}$. To regenerate the table with Python and NumPy, run `python generate-quaternion-sine-reference.py` in [reference/](reference/).
