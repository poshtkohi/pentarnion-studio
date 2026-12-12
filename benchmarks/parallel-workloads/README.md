# Parallel task benchmarks B2–B4

Run these benchmarks with PowerShell 7 and a Windows `penta-run.exe` build. The driver runs each configuration five times, including a serial reference and one, two, and four workers. It checks every result index and compares all displayed values with the serial reference. The raw JSON records each timing, scheduler activity, peak working set and result digest.

```powershell
./measure-parallel-workloads.ps1 -Runner '<path to penta-run.exe>' -Trials 5 `
  -Compiler 'GCC 16.2.0 UCRT64 Release' -CompilerFlags '-O3 -DNDEBUG'
```

The recorded build ran on Windows 10.0.26300 with an AMD Ryzen Threadripper 9970X, 32 physical cores and 64 reported logical processors. The raw results pin the executable by SHA-256. Each trial starts a fresh process. The internal timers exclude startup, source analysis, one warm-up invocation, data initialization and output formatting. Whole-process working set is sampled every 10 ms. These workloads use ordinary interpreted binary64 arithmetic and scheduler tasks. They use no native numerical solver or threaded BLAS routine.

| Workload | Scheduling | Serial | One worker | Two workers | Four workers |
|---|---|---:|---:|---:|---:|
| B2, 96 uniform recurrences | Static, grain 8 | 14.30 ms | 20.10 ms | 11.96 ms | 7.65 ms |
| B2, 1,024 tiny scalar calls | Static, grain 8 | 11.85 ms | 339.46 ms | 238.14 ms | 158.56 ms |
| B3, nested uneven tasks | Dynamic, grain 1 | 13.39 ms | 19.10 ms | 11.59 ms | 8.33 ms |
| B3, nested uneven tasks | Guided, grain 1 | 13.39 ms | 19.66 ms | 13.26 ms | 9.66 ms |
| B4, matrix capture and disjoint writes | Static, grain 8 | 13.48 ms | 14.41 ms | 9.08 ms | 6.54 ms |

Values are medians. Each parallel configuration reached its requested compute-task peak. The raw `summary` also gives each median's minimum and maximum across the five trials.

- **B2** contrasts useful arithmetic with tasks containing a single scalar expression. Four workers sped up the uniform recurrence and still took about thirteen times longer than serial on the tiny calls. This measures overhead for two workloads. Determining a general break-even or fallback threshold requires a wider granularity sweep.
- **B3** runs twelve outer cases with three unequal subproblems per case. The one-worker tests exercised nested task suspension. Dynamic scheduling was faster than guided on these inputs. The raw trials include the observed tail variability.
- **B4** broadcasts a 2,048-by-96 read-only matrix and writes 128 distinct scalar slots. Peak sampled working sets were 18.37 MiB serial and 18.73, 18.99 and 19.25 MiB with one, two and four workers. The tested executable supports disjoint scalar writes. Separate benchmarks are needed for larger tiles, allocator-level copy counts and sustained bandwidth.
