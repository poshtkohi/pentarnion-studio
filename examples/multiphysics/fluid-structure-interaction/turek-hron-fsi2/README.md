# Turek–Hron FSI2 startup

Open [project.pprj](project.pprj) and choose **Run File** on [turek-hron-fsi2.p](turek-hron-fsi2.p).

FSI2 uses a heavier beam and a faster inlet than [FSI1](../turek-hron-fsi1/README.md). The fluid accelerates from rest. This short run follows the first 6 ms of the two-second inlet ramp.

For a longer study, build the [standalone C++ host](../../../../src/multiphysics/README.md#run-a-moving-study) and run `mp_motion_host --fsi2 > ramp.csv`. It starts from rest with a 10 ms time step and reports the tip displacement, drag, lift and coupling diagnostics for 252 steps. The inlet reaches full speed at 2 s. The final 0.52 s show the initial response at constant inflow.

## Reading the result

The pressure field and tip trace show startup. The script checks mesh validity, nonzero motion and conservation of transferred work and force. `tip_history` gives displacement in metres. `force_history` includes both cylinder and beam.

A comparison of oscillation amplitudes and frequencies with the [FEATFLOW reference histories](https://wwwold.mathematik.tu-dortmund.de/~featflow/en/benchmarks/cfdbenchmarking/fsi_benchmark/fsi_reference.html) requires time-step and spatial refinement and many settled cycles. No such comparison can be inferred from this startup test.
