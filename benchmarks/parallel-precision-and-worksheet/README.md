# Exact arithmetic and worksheet benchmark

Run measure-precision-and-worksheet.ps1 with PowerShell 7 and the Windows penta-run.exe from the release build. The script writes raw trials with the tested executable's SHA-256 and host details. It checks that all displayed values match the serial run. Benchmark B7 also checks each multiprecision root against its defining equation inside the measured callback.

Each sample runs a new CLI process with the legacy OpenMP count set to 1. The program records an internal elapsed time and the driver also measures the whole process and samples its peak working set. The B7 measurement includes result formatting. The B9 worksheet measurement uses the normal headless worksheet reader, evaluator and cell ordering. It measures language submission, materialization, and the return from a cancelled task group after a channel handshake. It excludes desktop rendering and GUI event routing. The recorded build was the Windows UCRT64 Release candidate from the local checkout.

Median of five trials, in milliseconds.

| Workload | Serial | One worker | Two workers | Four workers |
|---|---:|---:|---:|---:|
| Exact rational and MP roots | 54.308 | 59.517 | 37.762 | 27.137 |
| Script submission and result adoption | 0.340 | 0.826 | 0.820 | 0.821 |
| Worksheet submission and result adoption | 0.351 | 0.920 | 0.826 | 0.876 |
| Script cancellation and group drain | | 0.117 | 0.139 | 0.113 |
| Worksheet cancellation and group drain | | 0.107 | 0.112 | 0.114 |

The executable starts a new process for every trial. Median whole-process times were 70–99 ms for B7 and 27–30 ms for B9. Approximate sampled whole-process working sets peaked at 29.3 MiB for B7 and 10.4 MiB for B9. For these short samples, a process can finish before the memory sampler sees its actual peak.
