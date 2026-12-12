# 1D Clifford Wave Propagation

A periodic Maxwell–Kerr wave in the built-in Clifford algebra $\mathrm{Cl}(3,0)$. The example runs linear and nonlinear propagation on three grids and checks the native finite-volume solution against an independent characteristic solution.

[![Final electric field profiles for linear and Kerr propagation. The legend identifies the initial wave, the characteristic solution and pdeflux samples.](figures/1D-clifford-wave-profiles-paper.png)](figures/1D-clifford-wave-profiles-paper.png)

*The grey curve is the initial electric field, the blue curve is the characteristic reference, and the orange diamonds are samples from the native solver.*

## Run the example

1. Keep the project folder together in a writable location and open [1D-clifford-wave-pde.pprj](1D-clifford-wave-pde.pprj) in Pentarnion Studio v1.0.0.
2. Select [1D-clifford-wave-pde.p](1D-clifford-wave-pde.p) and choose **Run File** to compute both propagation cases and regenerate the outputs.

## Model and numerical check

The periodic domain has length $L=1\thinspace\mathrm{m}$ and the initial electric amplitude is $A=10^8\thinspace\mathrm{V/m}$. In normalized coordinates $x=s/L$ and $\tau=v_0t/L$, the scalar equations on the active polarization are

```math
\partial_\tau d + \partial_x h = 0,\qquad
\partial_\tau h + \partial_x u = 0,\qquad
d=u+\rho u^3.
```

Here $u=E_1/A$ and $h=ZH_2/A$, with $Z$ the linear impedance and $v_0$ the linear wave speed. The native callback evaluates the flux in Clifford algebra with $D=d\thinspace e_1$, $H=h\thinspace e_2$, $J=e_1e_2$ and the constitutive relation $D=E+\rho((EE)E)$. The initial electric profile is $u(x,0)=\sin(2\pi x)$. The initial magnetic profile selects the right-going wave.

Both cases use the second-order Rusanov solver in `pdeflux` with CFL target $0.4$. The independent reference traces characteristics with normalized speed $1/\sqrt{1+3\rho u^2}$ and uses Gauss–Legendre quadrature to average $d$ and $h$ over each cell. The electric profile is reconstructed from the averaged $d$ for both solutions. The script also checks periodic conservation and the inactive Clifford coefficients.

Set `nonlinear_rho` to choose a nonnegative Kerr coefficient. It defaults to $0.5$. The script limits the common final time to the requested $\tau=0.75$ or 80% of the first characteristic-crossing time, whichever comes first. This keeps the reference in its smooth regime. The checked-in run ends at approximately $1.57\thinspace\mathrm{ns}$.

## Reference results

Mean absolute errors at the final time for the normalized electric and magnetic quantities, rounded from the checked-in CSV.

| Cells | Linear $u$ | Linear $h$ | Kerr $u$ | Kerr $h$ |
| ---: | ---: | ---: | ---: | ---: |
| 64 | 2.706 × 10⁻³ | 2.706 × 10⁻³ | 6.738 × 10⁻³ | 8.170 × 10⁻³ |
| 128 | 6.854 × 10⁻⁴ | 6.854 × 10⁻⁴ | 2.184 × 10⁻³ | 2.649 × 10⁻³ |
| 256 | 1.700 × 10⁻⁴ | 1.700 × 10⁻⁴ | 7.027 × 10⁻⁴ | 8.333 × 10⁻⁴ |

The observed electric-field convergence orders on these grids are 1.98–2.01 for linear propagation and 1.63–1.64 for Kerr propagation.

## Outputs

- [Paper figure](figures/1D-clifford-wave-profiles-paper.png) compares the initial and final profiles for both cases.
- [Convergence figure](figures/1D-clifford-wave-convergence.png) shows how the numerical errors change under grid refinement.
- [Convergence and diagnostics CSV](wave-convergence.csv) records errors, observed orders, conservation drift and CFL for all six runs.
- The [wave propagation movie](movies/1D-clifford-wave.mp4) contains 65 frames at 6.5 fps for 10 seconds of playback. The script exports an AVI on systems without MP4 support.
