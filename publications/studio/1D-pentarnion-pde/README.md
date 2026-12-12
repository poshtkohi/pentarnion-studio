# 1D Pentarnion reaction–diffusion

This experiment compares two bracketings of the same quadratic reaction on a periodic interval. Both simulations start from the same perturbed field in the Pentarnion algebra $A_1$ and use the same diffusion and solver settings.

<a href="figures/1D-component_scalar.png"><img src="figures/1D-component_scalar.png" width="760" alt="Scalar coefficient comparison showing space–time maps, late-time signals at four positions, and three spatial profiles for each bracketing"></a>

*Scalar coefficient $w$. The upper row uses $B(pp)$ and the lower row uses $(Bp)p$. Select the figure for the full-resolution PNG.*

## Run the project

1. Keep the complete project folder together, with [`styles-1d/`](styles-1d/), [`figures/`](figures/) and [`movies/`](movies/) beside the manifest.
2. In [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0), open [`1D-pentarnion-pde.pprj`](1D-pentarnion-pde.pprj).
3. Select [`1D-pentarnion-pde.p`](1D-pentarnion-pde.p) and choose **Run File**. Studio solves both cases and replaces any generated files with the same names.

The script writes ten PNG figures. With `write_mp4 = true` and the native Windows H.264 encoder available, it also generates ten MP4 clips. Set `write_mp4 = false` near the top of the script to export figures only.

## Model and numerical setup

The field has five real coefficients, $p(s,t)=w+xi+yj+zk+u\ell$, with position $s$ and model time $t$. The periodic problem is

```math
\frac{\partial p}{\partial t}
= 0.1\frac{\partial^2 p}{\partial s^2} + Ap
  + (1-\eta)B(pp) + \eta(Bp)p.
```

| Case | Reaction |
| --- | --- |
| $\eta=0$ | $Ap+B(pp)$ |
| $\eta=1$ | $Ap+(Bp)p$ |

| Setting | Value |
| --- | --- |
| Periodic domain | $0 \le s < 20$, with 128 distinct grid points |
| Solver | Studio C++ finite differences and classical RK4, with native Pentarnion products |
| Diffusion coefficient | 0.1 |
| Time integration | $0 \le t \le 120$, RK4 step 0.005 |
| Output cadence | Every 0.05 model-time units, including both endpoints, for 2,401 saved times |
| Work per case | 24,000 RK4 steps and 12,288,000 nodal reaction evaluations |

The initial field perturbs the scalar, $j$ and $\ell$ coefficients of the same uniform state with three small Fourier harmonics. A label such as “$i$ component” means the real coefficient of $i$. Closed curves display the sample at $s=0$ again at $s=20$. The statistics use the 128 distinct nodes.

## Figures

| Outputs | What they show |
| --- | --- |
| Component plates for [*w*](figures/1D-component_scalar.png), [*x*](figures/1D-component_i.png), [*y*](figures/1D-component_j.png), [*z*](figures/1D-component_k.png) and [*u*](figures/1D-component_ell.png) | Two rows comparing the bracketings. Each row shows a space–time map, late-time traces at $s=0,5,10,15$, and spatial profiles at $t=0,60,120$. |
| Scalar [filled surfaces](figures/1D-scalar_surfaces.png) and [wireframes](figures/1D-scalar_wireframes.png) | Three-dimensional views with position, model time and scalar coefficient as the axes. |
| [Endpoint diagnostics](figures/1D-endpoint_diagnostics.png) | Total spatial RMS, spatial RMS of the associator $[B,p,p]=(Bp)p-B(pp)$, late spatial Fourier power, and recurrence of the five-component spatial mean. |
| [Mode shifts and scalar mean](figures/1D-mode_shift_and_mean.png) | Continuum linear mode predictions alongside the late-time spatially averaged scalar signal. The $\eta=0$ growth-rate intercept, 0.351317, comes from the report’s homogeneous ODE calculation. |
| [Coefficient statistics](figures/1D-coefficient_statistics.png) | Spatial dispersion and spatial means of all five coefficients. The vertical range of each panel uses the five curves shown there. |

On each component plate, the maps share a colour scale and the spatial profiles share axis limits. Each probe panel takes its vertical range from its four traces over $80 \le t \le 120$, with a small margin. The plot templates supply labels, colours, legends and axes and hide the automatic coordinates and algebra footer. Studio exports the figures at 180 dpi with `layout="compact"` to reduce empty gutters. Component plates use a 28 × 14.5 cm canvas.

The Fourier diagnostic averages the squared norm of each positive spatial Fourier coefficient over $t=100,100.5,\ldots,120$. The recurrence diagnostic uses the unnormalised RMS difference between the five-component spatial mean and its lagged value, with a common anchor interval $80 \le t \le 112$.

## Movies

The clips show one spatial profile per frame. The horizontal axis is $s$, the vertical axis is the selected coefficient, and the title displays the model time. The coefficient scale is fixed throughout each clip.

| Coefficient | $B(pp)$, $\eta=0$ | $(Bp)p$, $\eta=1$ |
| --- | --- | --- |
| $w$ (scalar) | [MP4](movies/1D-eta0-scalar.mp4) | [MP4](movies/1D-eta1-scalar.mp4) |
| $x$ | [MP4](movies/1D-eta0-i.mp4) | [MP4](movies/1D-eta1-i.mp4) |
| $y$ | [MP4](movies/1D-eta0-j.mp4) | [MP4](movies/1D-eta1-j.mp4) |
| $z$ | [MP4](movies/1D-eta0-k.mp4) | [MP4](movies/1D-eta1-k.mp4) |
| $u$ | [MP4](movies/1D-eta0-ell.mp4) | [MP4](movies/1D-eta1-ell.mp4) |

Each clip has 201 frames at 15 fps and runs for 13.4 seconds. Frames span $t=0$ to $t=120$ in increments of 0.6 model-time units. Periodic, shape-preserving cubic interpolation draws the profile on 513 display points, passes through the 128 original nodes, and matches the value and slope at the seam.

## Reference checks

Both cases start at a spatial RMS of 0.000908295106229. The script checks the initial RMS against the three orthogonal harmonics and verifies the saved time count before plotting.

| Bracketing | Studio mean spatial RMS over $100 \le t \le 120$ | Independent report |
| --- | ---: | ---: |
| $B(pp)$ | 0.9360871 | 0.924373 |
| $(Bp)p$ | 0.0002105307 | 0.000210531 |

The detailed late-time trajectory for $B(pp)$ is sensitive to rounding. A separate RK4 implementation agreed with the Studio calculation to within $1.6 \times 10^{-11}$ per coefficient at $t=20$. For $(Bp)p$, the sampled return-error curve of the five-component spatial mean has a minimum at lag 5.80.
