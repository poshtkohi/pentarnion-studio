# Ordinary Pentarnion program benchmark

This Windows benchmark runs 16 independent recurrences. Each recurrence uses 400 steps of ordinary interpreted arithmetic and control flow. It uses no native user callback or numerical backend. The serial loop and each parallel configuration compute the same 16 values. The driver compares every displayed value with the serial reference and records elapsed time, process working set and observed scheduler activity.

From this directory, run the driver using PowerShell 7 and the built `penta-run.exe`.

```powershell
./measure-ordinary-user-recurrence.ps1 -Runner '<path to penta-run.exe>' -Trials 5 -OutputFile './ordinary-user-recurrence-trials.json'
```

The recorded run used the local Windows UCRT64 Release candidate with GCC 16.2.0, `-O3 -DNDEBUG`, Windows build 10.0.26300 and an AMD Ryzen Threadripper 9970X with 32 physical and 64 reported logical cores. The raw JSON pins the tested executable by SHA-256. Dynamic scheduling used grain 1. Each measurement starts a fresh CLI process and excludes startup, one warm-up recurrence and result formatting from its internal timer. The whole-process peak working set is sampled every 10 ms.

| Mode | Median time | Minimum–maximum | Observed peak compute tasks |
|---|---:|---:|---:|
| Serial | 45.45 ms | 45.07–46.38 ms | 0 |
| One worker | 49.80 ms | 47.58–52.49 ms | 1 |
| Two workers | 30.33 ms | 27.42–31.40 ms | 2 |
| Four workers | 17.78 ms | 17.54–31.85 ms | 4 |

The four-worker median was 2.56 times faster than the serial loop on this workload. Sampled peak working sets across all trial processes ranged from 9.4 to 10.5 MiB. These measurements characterize this one workload and this build. Other workloads and operating systems require separate runs.
