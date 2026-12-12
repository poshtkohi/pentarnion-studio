1D PENTARNION REACTION–DIFFUSION
Pentarnion Studio project | A₁ | periodic interval, 0 ≤ s < 20

Running the project
-------------------
Extract the whole project folder. Open 1D-pentarnion-pde.pprj in Pentarnion Studio,
select 1D-pentarnion-pde.p and choose Run File. The project has one executable
source file. Keep the styles-1d, figures and movies folders beside the manifest.
The styles-1d templates set the labels, colours, legends and axes.
They hide the automatic coordinates and algebra footer on every figure.

The default run solves both endpoints and writes ten lossless PNG figures
and ten MP4 clips. Set write_mp4 = false near the top of the script for a
figures-only run. The MP4s use the native Windows H.264 encoder when
available. Re-running replaces the generated files with the same names.

The experiment
--------------
At each position the field is p = w + xi + yj + zk + uℓ. Both runs use the
same 128-point periodic grid, initial field, diffusion coefficient 0.1,
time step 0.005 and output interval 0.05. The final model time is 120.
There are 2,401 saved times. Only the quadratic product changes.

    eta = 0     A p + B(pp)
    eta = 1     A p + (Bp)p

A plot label such as “i component” means the real coefficient multiplying i.
The three-dimensional surfaces plot space, model time and one coefficient.
Closing a curve at s = 20 repeats the sample at s = 0 for display. All
statistical calculations use the 128 distinct grid points.

Figures
-------
1D-component_scalar.png, 1D-component_i.png, 1D-component_j.png, 1D-component_k.png
and 1D-component_ell.png compare the endpoints in two rows. Each row gives a
space–time map, the late-time signals at s = 0, 5, 10 and 15, and the
periodic spatial profile at t = 0, 60 and 120. Each probe panel sets its
vertical range from its four signals over 80–120 s, with a small margin.
Both rows share the map colours and the spatial-profile axis limits. Studio
renders the component plates on a 28 × 14.5 cm canvas at 180 dpi and uses
compact layout to reduce the empty gutters before saving the PNG.

1D-scalar_surfaces.png and 1D-scalar_wireframes.png show the two scalar fields
as a filled surface and an open mesh, respectively.

1D-endpoint_diagnostics.png shows total spatial RMS, spatial RMS of [B,p,p],
late spatial Fourier power and recurrence of the full five-component mean.
The spectrum averages the squared norm of each positive Fourier
coefficient over t = 100, 100.5, …, 120. Recurrence uses unnormalised
RMS return error on the common anchor interval 80 ≤ t ≤ 112.

1D-mode_shift_and_mean.png compares the continuum linear mode prediction
with the late-time signal of the spatially averaged scalar coefficient.
The growth-rate intercept 0.351317 is the estimate from the report's
homogeneous ODE calculation.

1D-coefficient_statistics.png compares spatial dispersion in each of the
five components and shows their spatial means. Each panel sets its
vertical range from the five curves it shows.

Movies
------
The 1D-eta0-*.mp4 and 1D-eta1-*.mp4 files show one spatial profile per frame.
The horizontal axis is position s and the vertical axis is the selected
coefficient. The title shows the current model time. Each clip uses a
fixed coefficient scale and 201 frames at 15 fps, covering t=0 through
t=120 in 0.6-second model-time steps. Playback lasts 13.4 seconds.
Periodic, shape-preserving cubic interpolation draws each frame on 513
display points. The curve passes through the 128 original nodes and
matches its value and slope at the periodic seam.

Reference calculation
---------------------
The reference run used the Studio C++ finite-difference/RK4 solver and
native Pentarnion product routines with a time step of 0.005. Each run
used 24,000 RK4 steps and 12,288,000 nodal reaction evaluations.

Both runs began at spatial RMS 0.000908295106229. Over 100 ≤ t ≤ 120, the
mean spatial RMS was 0.9360871 at eta = 0 and 0.0002105307 at eta = 1.
The report's independently obtained means were 0.924373 and 0.000210531.
The irregular endpoint's detailed late-time trajectory is sensitive to
rounding. In a further independent RK4 implementation, the fields agreed
with the Studio-kernel calculation to within 1.6e-11 per coefficient at
t = 20. At eta = 1 the five-component mean has a return-error minimum at
lag 5.80 on the sampled grid.

The ten figures are exported directly by Studio with layout="compact".
It preserves the plotted pixels and 180 dpi resolution while removing
excess white space between subplots.
