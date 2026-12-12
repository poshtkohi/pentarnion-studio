2D PENTARNION REACTION-DIFFUSION EXAMPLE
=====================================

Project file: project.pprj
Entry script: 2D-pentarnion-pde.p

This is the two-spatial-dimensional extension of pentarnion-pde(1).p.
All executable code is in the single .p file. The five JSON files in
styles-2d contain only plot labels, typography, and fixed display ranges.

RUNNING THE EXAMPLE
-------------------

1. Extract the whole folder, keeping its files and subfolders together.
2. In Pentarnion Studio, use Open Project and select project.pprj.
3. Studio opens 2D-pentarnion-pde.p. Use Run File to start the example.

The manifest selects language version 0.2 and A_gamma_v1 with gamma=1.
Its containing folder is the project root, so the existing relative paths
to styles-2d/, figures/ and movies/ resolve without manual path changes.

The figures/ and movies/ output folders are included. All output names
begin with 2D-, so they are distinct from the original 1D example.
Running the example again replaces outputs with the same names.

MODEL AND NOTATION
------------------

p_t = nu*(p_s1s1 + p_s2s2) + A*p
      + (1 - eta)*B*(p*p) + eta*(B*p)*p.

p(s1,s2,t) = w + x*i + y*j + z*k + u*ell.

The spatial axes are s1 and s2. The symbols x and y remain field
components; they are not reused as spatial coordinate labels.

The coefficients and algebra are retained from the supplied example:

  gamma = 1
  nu = 0.1
  A = -1/2 - 2*i + j/2 - k - ell/2
  B = 1 + 2*j - ell/2
  base_state = (1 - i - j + k - ell)/2

The runs compare eta = 0, B(pp), and eta = 1, (Bp)p, with identical
initial data and periodic boundary conditions in both spatial directions.
The domain is [0,20) x [0,20), sampled at 64 x 64 distinct periodic nodes.

With theta1 = 2*pi*s1/20 and theta2 = 2*pi*s2/20, the initial field is

  base_state
  + 0.001*sin(theta1)
  + 0.0007*cos(2*theta2)*j
  + 0.0004*sin(3*theta1 + theta2 + 0.3)*ell.

The perturbation varies in both spatial directions. Its initial spatial
RMS is 0.0009082951062292474. This is not a replicated 1D solution.

The solver uses centred spatial differences and RK4, with time step
0.005, final time 120 s, and saved samples every 1 s. The computation
continues through consecutive 4 s intervals, always using the preceding
full final state. The intervals keep each native solver call within its
normal work allowance; they do not restart the physical experiment.
Both endpoint histories are retained together. A separate movie record
is created and released for each endpoint, within Studio's aggregate
array-storage allowance.

The solver requests up to eight workers. A progress line is printed after
each completed 4 s interval, showing eta and physical model time.

STATIC OUTPUTS
--------------

All static plots hide Studio's automatic coordinate/algebra footer.
The mathematical captions still state the conditions used for each panel.

figures/2D-bracketing-diagnostics.png
  Three panels: log10 sigma_s1s2(t), the associator RMS, and the late spatial
  mean of w. Blue denotes eta=0 and orange denotes eta=1. Time axes
  use t(s). No automatic mixed legends are used.

figures/2D-w-snapshots.png
figures/2D-x-snapshots.png
figures/2D-y-snapshots.png
figures/2D-z-snapshots.png
figures/2D-u-snapshots.png
  One six-panel plate per component. Columns are t=40,80,120 s;
  the first row is eta=0 and the second row is eta=1. Each panel names
  its component and states eta, the bracketing, t, and gamma.

  The three original fields are selected once into a compact snapshot
  record. This preserves every spatial node and avoids repeatedly
  scanning the complete history when drawing each component panel.

figures/2D-w-mesh.png
  The two spatial w meshes at t=120 s. Every second computational node
  is drawn to keep the mesh edges visible; the simulation and snapshot
  plates retain the full grid.

The same static colour/height limits are used for every displayed time
and both eta values, separately for each component:

  w: [-4, 1.5]    x: [-2, 1.5]    y: [-4, 1.5]
  z: [-1.5, 3]    u: [-1.5, 3]

The code checks the computed extrema before rendering to avoid silent
clipping. If you change the experiment and a range check fails, update
both the matching JSON template and check_2d_display_ranges.

Periodic edge copies are added only for display, so the visible figures
reach s1=20 and s2=20 without a gap. Means and RMS values include each
distinct computational node exactly once.

CSV DATA
--------

figures/2D-diagnostics.csv has five columns, without a header row:
  t, sigma_eta0, sigma_eta1, mean_w_eta0, mean_w_eta1.

sigma_s1s2(t) is the spatial RMS deviation of the full five-coordinate field
from its spatial mean, using the Euclidean coordinate norm.

figures/2D-associator.csv has three columns, without a header row:
  t, associator_RMS_eta0, associator_RMS_eta1.

The associator is defined here as [B,p,p] = (B*p)*p - B*(p*p).
Its RMS includes all distinct spatial nodes, at samples every 2 s.
Neither this norm nor sigma_s1s2(t) is described as a conserved energy.

MOVIES
------

write_mp4 = true is the default. On a Studio build with MP4 support,
the code writes all ten files directly to movies/ without playing them:

  2D-eta0-w.mp4    2D-eta1-w.mp4
  2D-eta0-x.mp4    2D-eta1-x.mp4
  2D-eta0-y.mp4    2D-eta1-y.mp4
  2D-eta0-z.mp4    2D-eta1-z.mp4
  2D-eta0-u.mp4    2D-eta1-u.mp4

Each movie frame is the instantaneous component over the s1-s2 plane.
Height is w, x, y, z, or u; time advances through the frames. Each clip
contains t=0,1,...,120 s, at 12 frames per second, with a 960 x 640 frame.
The playback duration is about 10.1 s; model time is accelerated.

The native exporter holds its scale fixed within each clip. The verified
API does not establish an identical scale between separate eta clips.
The static figures provide the comparison with matched scales.

The exportvideo title/font/axis options follow the interface in your
attached 1D script. They require the Studio version that supports those
options. A build lacking an MP4 encoder skips movies and reports this
in the console. MP4 codec availability alone does not establish support
for all of the newer label options.

NUMERICAL CHECKS AND SCOPE
--------------------------

run_validation = true runs two short checks before the main experiment:

  1. A Fourier diffusion mode on a non-square 16 x 12 grid, with all five
     field coordinates, compared with exact semidiscrete diffusion.
  2. Reduction of the 2D solver to the 1D solver for initial data independent
     of s2, for each of the two bracketings.

The checks were executed in the supplied Studio numerical runtime:
the maximum diffusion error was 1.17e-15, and the two dimensional-
reduction errors were 4.58e-16 and 0. A separate non-square fixture
verified movie frame ordering and both periodic display seams exactly.

The full native 64 x 64 integrations for both eta values reached t=120.
The complete plotting/CSV stage was tested separately on full-sized
synthetic fields, including the compact snapshot selection. All seven
PNG exports and both CSV exports passed, with the selected snapshots
matching the original fields exactly. The native check images use
synthetic data and are not included as scientific results in this package.

The validation scopes are separate: an earlier complete-run candidate
exposed an overlong vector in its extrema helper after the integrations.
That helper was corrected to a two-stage matrix reduction and validated
in the full-size plotting test. The exact final file has not been rerun
as a single end-to-end request on the desktop GUI.

The final movie-record helper was also executed with all 121 timestamps
on a non-square 16 x 12 grid. All five components and both periodic
edges matched the source exactly at the first and last times. Separate
full-size checks verified that one movie record at a time fits alongside
both retained field histories.

The default 64 x 64 grid is a practical demonstration setting. It is
not a claim of continuum convergence. Quantitative conclusions for the
paper should be supported by spatial and temporal refinement studies;
late sensitive trajectories need not coincide point by point. A finer
grid also requires fewer retained full-field samples or separate runs
to respect the storage limits; adjust the documented plot/movie sample
selectors when changing the output schedule. Changing the domain size
requires updating the spatial limits in the JSON templates as well.

VALIDATION ENVIRONMENT
----------------------

The supplied parser, native PDE solvers, interpreter and static PNG
exporter are used for execution checks. The Linux headless PNG fallback
does not reproduce the GUI's mathematical typography and colourbars.
Use Studio's normal GUI export for the intended final paper figures.
Axis-label offset is controlled inside the renderer, rather than by a
verified script option. The script uses concise labels and clear layouts.

Windows MP4 encoding and the newer labelled-exportvideo interface cannot
be executed in this Linux validation environment. Movie data layout is
verified; the encoding and final movie typography remain to be checked
in the Studio installation used for your attached 1D script.
