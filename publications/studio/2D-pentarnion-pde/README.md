# 2D Pentarnion reaction–diffusion

Compare two bracketings of a quadratic reaction term in a five-component Pentarnion field. Both runs start from the same periodic field on [0, 20) × [0, 20). This is the two-dimensional counterpart of the [1D reaction–diffusion project](../1D-pentarnion-pde/).

<a href="figures/2D-w-snapshots.png"><img src="figures/2D-w-snapshots.png" width="760" alt="Heatmaps of the scalar field w at 40, 80 and 120 seconds. The upper row has persistent spatial structure, while the lower row is nearly uniform at each time."></a>

*Scalar component $w$ at 40, 80 and 120 s. The upper row uses $B(pp)$ and the lower row uses $(Bp)p$. The panels share one colour scale.*

## Run in Studio

1. Copy the [project folder](./) to a writable directory, keeping [styles-2d/](styles-2d/), [figures/](figures/) and [movies/](movies/) beside the manifest.
2. In [Pentarnion Studio v1.0.0](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0), choose **Open Project** and open [project.pprj](project.pprj). It selects language 0.2 and the algebra `A_gamma_v1` with $\gamma=1$.
3. Open [2D-pentarnion-pde.p](2D-pentarnion-pde.p) and choose **Run File**. The console reports the bracketing parameter and physical time after every completed 4 s interval.

The script contains the model, validation, diagnostics and exports. The JSON styles set labels, typography and display ranges. Rerunning the project overwrites the previous exports with the same names.

## Model and numerical settings

```math
\begin{aligned}
\partial_t p &= \nu\left(\partial_{s_1}^2 p + \partial_{s_2}^2 p\right)
  + Ap + (1-\eta)B(pp) + \eta(Bp)p, \\
p &= w + xi + yj + zk + u\ell.
\end{aligned}
```

The spatial coordinates are $s_1$ and $s_2$. The five field components are $w$, $x$, $y$, $z$ and $u$. The run with $\eta=0$ uses $B(pp)$ and the run with $\eta=1$ uses $(Bp)p$. Both use periodic boundaries and the same coefficients and initial field.

```math
\begin{aligned}
A &= -\tfrac12-2i+\tfrac12j-k-\tfrac12\ell, \\
B &= 1+2j-\tfrac12\ell, \\
p_{\mathrm{base}} &= \tfrac12(1-i-j+k-\ell).
\end{aligned}
```

With $\theta_1=2\pi s_1/20$ and $\theta_2=2\pi s_2/20$, the initial field is

```math
p(s_1,s_2,0)=p_{\mathrm{base}}+0.001\sin(\theta_1)
  +0.0007\cos(2\theta_2)j+0.0004\sin(3\theta_1+\theta_2+0.3)\ell.
```

The initial perturbation varies in both spatial directions and has a spatial RMS of approximately $9.083\times10^{-4}$.

| Setting | Value |
| --- | --- |
| Spatial grid | 64 × 64 distinct periodic nodes on [0, 20) × [0, 20) |
| Spatial discretisation | Centred differences with $\nu=0.1$ |
| Time integration | Classical RK4 with a 0.005 s step |
| Saved times | Every 1 s from 0 through 120 s |
| Native solver calls | Consecutive 4 s intervals, each starting from the preceding final field |
| Parallel work | Up to eight requested workers |

Both endpoint histories are retained for diagnostics. The script constructs and releases one movie record at a time to stay within Studio’s array-storage allowance.

## Figures and data

| Export | Contents |
| --- | --- |
| [Bracketing diagnostics](figures/2D-bracketing-diagnostics.png) | Spatial spread on a logarithmic scale, associator RMS, and the spatial mean of $w$ over the final 40 s. Blue marks $\eta=0$ and orange marks $\eta=1$. |
| Component comparisons | Two rows for $\eta=0$ and $\eta=1$, with columns at 40, 80 and 120 s. [w](figures/2D-w-snapshots.png) · [x](figures/2D-x-snapshots.png) · [y](figures/2D-y-snapshots.png) · [z](figures/2D-z-snapshots.png) · [u](figures/2D-u-snapshots.png) |
| Paper heatmaps | The three $\eta=0$ snapshots for each component. [w](figures/2D-w-snapshots-paper.png) · [x](figures/2D-x-snapshots-paper.png) · [y](figures/2D-y-snapshots-paper.png) · [z](figures/2D-z-snapshots-paper.png) · [u](figures/2D-u-snapshots-paper.png) |
| Paper surfaces | Full-grid 3D views of the same $\eta=0$ snapshots. [w](figures/3D-w-snapshots-paper.png) · [x](figures/3D-x-snapshots-paper.png) · [y](figures/3D-y-snapshots-paper.png) · [z](figures/3D-z-snapshots-paper.png) · [u](figures/3D-u-snapshots-paper.png) |
| [Final-time mesh comparison](figures/2D-w-mesh.png) | $w$ at 120 s for both bracketings, drawing every second node for readability. |

The snapshots retain the full computational grid. Periodic edge copies close the visual seams. Every mean and RMS in the diagnostics counts each distinct node once. Static plots omit the automatic coordinate and algebra footer while retaining the mathematical captions.

Each component has fixed colour and height limits across the static comparisons.

| Component | $w$ | $x$ | $y$ | $z$ | $u$ |
| --- | --- | --- | --- | --- | --- |
| Range | [−4, 1.5] | [−2, 1.5] | [−4, 1.5] | [−1.5, 3] | [−1.5, 3] |

If the extrema check fails after a parameter change, update both the matching JSON style and the bounds in `check_2d_display_ranges`.

| CSV, without a header row | Cadence | Columns in order |
| --- | --- | --- |
| [2D-diagnostics.csv](figures/2D-diagnostics.csv) | 1 s | `t, sigma_eta0, sigma_eta1, mean_w_eta0, mean_w_eta1` |
| [2D-associator.csv](figures/2D-associator.csv) | 2 s | `t, associator_RMS_eta0, associator_RMS_eta1` |

Here $\sigma_{s_1,s_2}(t)$ is the spatial RMS deviation from the spatial mean, using the Euclidean norm of the five coordinates. The associator is $[B,p,p]=(Bp)p-B(pp)$. Both are diagnostic quantities. The console also reports the mean spatial RMS for each run over 100–120 s.

## Movies

With `write_mp4 = true` (the default), a compatible build writes ten clips directly to [movies/](movies/), one for each component and bracketing.

| Coefficient | $B(pp)$, $\eta=0$ | $(Bp)p$, $\eta=1$ |
| --- | --- | --- |
| $w$ (scalar) | [MP4](movies/2D-eta0-w.mp4) | [MP4](movies/2D-eta1-w.mp4) |
| $x$ | [MP4](movies/2D-eta0-x.mp4) | [MP4](movies/2D-eta1-x.mp4) |
| $y$ | [MP4](movies/2D-eta0-y.mp4) | [MP4](movies/2D-eta1-y.mp4) |
| $z$ | [MP4](movies/2D-eta0-z.mp4) | [MP4](movies/2D-eta1-z.mp4) |
| $u$ | [MP4](movies/2D-eta0-u.mp4) | [MP4](movies/2D-eta1-u.mp4) |

Each clip contains 121 frames from 0 to 120 s at 12 fps and 960 × 640 pixels, giving about 10.1 s of playback. Frame height shows the instantaneous field component over the $s_1$–$s_2$ plane. The exporter holds the scale fixed within each clip. Use the static figures for comparisons that need matched scales.

Labelled clips require a build that supports the title, font and axis options of `exportvideo`, plus a working MP4 encoder. Studio reports when MP4 is unavailable and completes the static outputs. Set `write_mp4 = false` near the top of the experiment settings for a figures-only run.

## Numerical checks and reproducibility

With `run_validation = true` (the default), the script runs these checks before the main simulation.

| Check | Acceptance threshold | Previously observed maximum error |
| --- | ---: | ---: |
| Five-coordinate Fourier diffusion on a non-square 16 × 12 grid against exact semidiscrete decay | $10^{-9}$ | $1.17\times10^{-15}$ |
| Reduction to the matched 1D solver for data independent of $s_2$ | $10^{-10}$ | $4.58\times10^{-16}$ for $\eta=0$, zero for $\eta=1$ |

The original validation reached 120 s for both native integrations. A follow-up test using synthetic full-size fields exercised the extrema reduction, snapshot selection and plotting separately. A non-square movie fixture checked frame order, both periodic seams and all five components at the first and last of the 121 saved times. Separate storage checks covered one movie record alongside both histories. This evidence covers numerical integration, plotting and movie data preparation as separate checks. Use Studio’s normal GUI export for the intended figure typography and colourbars. Final Windows MP4 rendering is outside the scope of those Linux headless checks.

For quantitative comparisons, refine the spatial grid and time step and compare diagnostics over the time interval of interest. Late sensitive trajectories can diverge point by point at different resolutions. If you change the output schedule or grid, also check the snapshot selectors and retained-history storage limits. If you change the domain size, update the spatial limits in the style JSONs as well.
