# Vortex shedding behind a cylinder

Follow the onset of a cylinder wake at a nominal Reynolds number of 100. A short inlet perturbation breaks symmetry. The left panel shows the final vorticity and the right panel samples cross-stream motion at a fixed point.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [transient-vortex-shedding.p](transient-vortex-shedding.p) with **Run File**.

The pathline starts near the inlet at (0.04, 0.10) m. Its last point can precede the final frame if the particle leaves the computational domain. The particle follows velocities interpolated between saved frames. Track the last location as you refine the saved times and particle step.

## Compare time resolution and duration

The channel is 1.2 m long. The script requests 21 snapshots over 1.2 s and advances in 0.02 s steps. Its check detects both signs of the transverse velocity during startup. The vorticity display uses a symmetric range of ±35 s⁻¹ to reveal the wake. Larger magnitudes near the cylinder share the endpoint colours. Signal oscillations in this interval can include the imposed perturbation. To measure a shedding frequency, extend the downstream domain and simulation, let transients decay, refine the wake mesh, and compare successive cycles on smaller time steps. The [DFG periodic benchmark](https://wwwold.mathematik.tu-dortmund.de/~featflow/en/benchmarks/cfdbenchmarking/flow/dfg_benchmark2_re100.html) describes the longer reference experiment.

Set `export_mp4=true` to write `cylinder-wake.mp4` on a build with MP4 support. This replaces the previous movie of the same name. The 10 fps playback slows the motion. The movie covers the entire channel and the static figure focuses on the near wake.
