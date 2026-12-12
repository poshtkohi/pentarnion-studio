# Native solvers and a bounded pipeline

Run these benchmarks with the CLI executable from a local Windows build. Keep `ode-ensemble.p`, `ensemble-algebra.json`, `fitting-and-linalg.p`, `bounded-pipeline.p`, and the driver together.

```powershell
pwsh -File .\measure-native-and-pipeline.ps1 -Runner C:\path\to\penta-run.exe -Trials 5
```

The driver runs the serial implementation with one compute slot. It then runs the task implementation with one, two and four compute slots. Each mode starts with a separate empty model cache and records one cold end-to-end process time. Subsequent trials start a fresh runner process with that mode's existing cache. The script reports both end-to-end process time and the internal interval after a warm-up call. The raw JSON includes minimum, median and maximum durations, sampled peak runner working set, the scheduler's measured peak, all result lines, CPU model, executable hash, and native-module hashes. Compiler child working sets are excluded.

| Workload | Calculation | Validation |
|---|---|---|
| B5 | 24 pairs of real and nonassociative algebra decays with different rates and integration horizons, using BDF with `rtol=1e-9` and `atol=1e-11` | Both terminal values agree with the analytic solution within `1e-7`. All 48 terminal values and step counts match the printed serial results. |
| B6 | 12 native BDF/Ceres parameter fits interleaved with independent 48 × 48 native matrix products. Each fit and matrix product requests one inner thread. | Rate and initial value match the manufactured data within `1e-6`. The matrix product meets a Frobenius error bound of `1e-11`. Reported scalars match the serial result within `5e-10 × (1 + abs(reference))`. |
| B8 | Four in-order stages process 128 samples through three channels with capacity four. The simulator advances 30 recurrence steps per sample. | The serial and pipeline runs consume all 128 values and produce the same printed sum of squares. |

The local executable used the UCRT64 Release configuration with GCC 16.2.0 and `-O3 -DNDEBUG`. The host reported an AMD Ryzen Threadripper 9970X with 32 physical cores in the CPU model name and 64 logical processors available to the process. Windows reported build 26300. Native backends in this build were SUNDIALS 7.9.0, Ceres 2.2.0 and OpenBLAS 0.3.34. The driver limits OpenBLAS and OpenMP to one thread per outer call. These measurements are for the executable hashes in the raw records and depend on host load.

The current raw report is [native-and-pipeline-current-trials.json](native-and-pipeline-current-trials.json). Medians are in seconds for three warm trials per mode.

| Workload | Serial | Task API, 1 slot | Task API, 2 slots | Task API, 4 slots |
|---|---:|---:|---:|---:|
| B5 | 0.4994 | 0.5032 | 0.3691 | 0.2165 |
| B6 | 0.8920 | 0.8909 | 0.4951 | 0.4132 |
| B8 | 0.0302 | 0.0481 | 0.0392 | 0.0425 |

The scheduler recorded four active slots in each four-slot run. The four-slot ODE and fitting cases ran 2.31× and 2.16× as fast as their serial versions on this host. In the small pipeline, one compute-heavy stage and three light stages leave limited work to overlap. The two-slot and four-slot pipeline runs spent longer than the serial loop even with all outputs validated.
