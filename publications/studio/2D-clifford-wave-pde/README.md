# 2D Clifford Maxwell–Kerr waves

Open `2D-clifford-wave-pde.pprj` in Pentarnion Studio and run `2D-clifford-wave-pde.p` with **Run File**. The project uses the native 2D `pdeflux` overload and an H.264 encoder. Keep the `styles` folder with the project. A successful run regenerates `wave-convergence.csv`, two PNG figures, and two MP4s in the project folder. Both movies show the magnetic field $h$ as a 3D surface over $s_1,s_2$, with fixed camera, axis limits and colour scale throughout each clip. Horizontal arrows show the in-plane electric field and sit slightly above the surface for visibility. Both movies retain all 60 frames at 6 fps. The times beside the titles are physical simulation times in seconds.

Verified with Pentarnion Studio 0.2, Windows Release, executable SHA-256 `FBB00AA2481AB39F9F7B2326F04CBB53D75F8F92F0D1054ADF01D43A78295962`.

## Movies

- [Standing wave](movies/2D-clifford-wave-standing.mp4)
- [Diagonal Kerr wave](movies/2D-clifford-wave-kerr-diagonal.mp4)

## Model and discretization

The periodic square has side length $L=1\thinspace\mathrm{m}$. Cartesian cells store area means of the two electric displacement coefficients $d_1,d_2$ of $D\in\mathrm{Cl}(3,0)$ and the normalized perpendicular magnetic field $h=ZH_3/A$. The electric field is scaled by $A=10^8\thinspace\mathrm{V/m}$, and $\tau=v_0t/L$ with $v_0=1.99861638666547\times10^8\thinspace\mathrm{m/s}$. The Kerr relation is $D=E+\rho(EE)E$, and the normal flux for $J=e_1e_2$ is $(h(nJ),\langle E(nJ)\rangle_0)$.

The script uses a single unsplit finite-volume update for the two dimensions. The C++ solver builds a shared Rusanov flux for each periodic face, applies limited linear reconstruction and uses SSPRK2 time stepping. The maximum step satisfies $\Delta\tau(1/\Delta x+1/\Delta y)\leq 0.4$. The script calls the native overload as follows.

```penta
return pdeflux(maxwell_flux_2d, x_faces, y_faces, initial,
    options(times=times, speed=1.0, cfl=cfl, order=2, max_seconds=300,
        parameters=options(rho=rho, rotated_x=C.e1*plane, rotated_y=C.e2*plane)));
```

The linear standing wave superposes two non-collinear diagonal modes. The benchmark uses analytical cell averages at $\tau=T/8$ and $T=1/\sqrt{2}$. The nonlinear case has $\rho=0.5$ and depends on the single travelling phase $x+y$. It is run on the same 2D grid and compared with a diagonal characteristic solution prior to crossing. The reference uses 12-point Gauss–Legendre area averages in each direction, checked against an 8-point rule. Recovered electric components use the Kerr inverse of the displacement mean on both sides of the comparison.

## Measured convergence and diagnostics

The CSV contains 33 rows. Case 1 is the standing wave at the two comparison times, and case 2 is the diagonal Kerr wave. Component IDs 1 through 5 denote $d_1,d_2,h,u_1,u_2$, respectively. Errors are in normalized field units. The first-grid order fields are zero placeholders. Only $d_1,d_2,h$ have conservation diagnostics. The divergence columns report periodic centered differences applied to the displacement cell averages.

| Benchmark | Field | 32² mean / max | 64² mean / max | 128² mean / max | Mean orders | Max orders |
|---|---|---:|---:|---:|---:|---:|
| Standing at $T/8$ | $d_1$ | 1.2482 × 10⁻³ / 8.0166 × 10⁻³ | 2.3558 × 10⁻⁴ / 1.7793 × 10⁻³ | 4.9801 × 10⁻⁵ / 4.3556 × 10⁻⁴ | 2.406 / 2.242 | 2.172 / 2.030 |
| Standing at $T/8$ | $d_2$ | 1.2482 × 10⁻³ / 8.0166 × 10⁻³ | 2.3558 × 10⁻⁴ / 1.7793 × 10⁻³ | 4.9801 × 10⁻⁵ / 4.3556 × 10⁻⁴ | 2.406 / 2.242 | 2.172 / 2.030 |
| Standing at $T/8$ | $h$ | 1.8291 × 10⁻³ / 7.9941 × 10⁻³ | 3.4516 × 10⁻⁴ / 1.4833 × 10⁻³ | 6.9029 × 10⁻⁵ / 3.5174 × 10⁻⁴ | 2.406 / 2.322 | 2.430 / 2.076 |
| Standing at $T$ | $d_1$ | 7.0750 × 10⁻³ / 1.8461 × 10⁻² | 1.7450 × 10⁻³ / 5.1180 × 10⁻³ | 4.2913 × 10⁻⁴ / 1.3470 × 10⁻³ | 2.019 / 2.024 | 1.851 / 1.926 |
| Standing at $T$ | $d_2$ | 7.0750 × 10⁻³ / 1.8461 × 10⁻² | 1.7450 × 10⁻³ / 5.1180 × 10⁻³ | 4.2913 × 10⁻⁴ / 1.3470 × 10⁻³ | 2.019 / 2.024 | 1.851 / 1.926 |
| Standing at $T$ | $h$ | 4.2580 × 10⁻³ / 1.2035 × 10⁻² | 4.6007 × 10⁻⁴ / 1.7598 × 10⁻³ | 5.4828 × 10⁻⁵ / 3.1553 × 10⁻⁴ | 3.210 / 3.069 | 2.774 / 2.480 |
| Diagonal Kerr at end | $d_1$ | 1.9153 × 10⁻² / 5.7077 × 10⁻² | 7.8991 × 10⁻³ / 5.4077 × 10⁻² | 2.5615 × 10⁻³ / 3.4741 × 10⁻² | 1.278 / 1.625 | 0.078 / 0.638 |
| Diagonal Kerr at end | $d_2$ | 1.9153 × 10⁻² / 5.7077 × 10⁻² | 7.8991 × 10⁻³ / 5.4077 × 10⁻² | 2.5615 × 10⁻³ / 3.4741 × 10⁻² | 1.278 / 1.625 | 0.078 / 0.638 |
| Diagonal Kerr at end | $h$ | 2.1168 × 10⁻² / 5.9832 × 10⁻² | 8.5597 × 10⁻³ / 5.9317 × 10⁻² | 2.7548 × 10⁻³ / 3.8152 × 10⁻² | 1.306 / 1.636 | 0.012 / 0.637 |
| Diagonal Kerr at end | $u_1$ | 1.2056 × 10⁻² / 4.8962 × 10⁻² | 4.7860 × 10⁻³ / 3.4051 × 10⁻² | 1.6192 × 10⁻³ / 2.1383 × 10⁻² | 1.333 / 1.564 | 0.524 / 0.671 |
| Diagonal Kerr at end | $u_2$ | 1.2056 × 10⁻² / 4.8962 × 10⁻² | 4.7860 × 10⁻³ / 3.4051 × 10⁻² | 1.6192 × 10⁻³ / 2.1383 × 10⁻² | 1.333 / 1.564 | 0.524 / 0.671 |

The maximum absolute drift in a conserved spatial integral was $1.2334\times10^{-17}$. The maximum inactive Clifford coefficient was 0. The largest combined CFL was 0.4. For the diagonal Kerr case, crossing occurs at normalized time 0.278. The comparison ends at 0.222, 80% of that time ($1.1118\times10^{-9}\thinspace\mathrm{s}$).

| Benchmark | Time (s) | 128² steps | 32² divergence mean / max | 128² divergence mean / max |
|---|---:|---:|---:|---:|
| Standing at $T/8$ | 4.4225 × 10⁻¹⁰ | 57 | 1.0889 × 10⁻² / 4.1898 × 10⁻² | 2.2328 × 10⁻³ / 2.2800 × 10⁻² |
| Standing at $T$ | 3.5380 × 10⁻⁹ | 453 | 4.3152 × 10⁻² / 1.1517 × 10⁻¹ | 5.1864 × 10⁻³ / 3.1102 × 10⁻² |
| Diagonal Kerr at end | 1.1118 × 10⁻⁹ | 143 | 0.0000 / 0.0000 | 0.0000 / 0.0000 |

The script checks the four signs of the Cartesian normal flux, exact uniform-state preservation on a 15×23 grid, x-only and y-only agreement with the existing 1D solver, and leakage into the inactive Clifford coefficients. The C++ and language tests cover the rectangular solver, combined CFL, stage time, and output layout.

## Paper caption

**Linear planar Clifford standing wave at $\tau=T/8$ ($t=4.4225\times10^{-10}\thinspace\mathrm{s}$).** (a) Analytical cell averages and (b) the Studio finite-volume solution on a periodic $128\times128$ grid. Arrows show the normalized in-plane electric field $(u_1,u_2)$ at the same scale. (c) Pointwise Euclidean error of the electric field recovered from cell averages, shown in units of $10^{-4}$, with maximum normalized error $6.1598\times10^{-4}$. (d) The numerical magnetic field from panel (b), shown as a 3D surface with $h=ZH_3/A$ as height. Panels (a), (b), and (d) use the same magnetic colour scale $[-1,1]$.
