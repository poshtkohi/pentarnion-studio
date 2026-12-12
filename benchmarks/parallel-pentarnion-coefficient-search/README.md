# Parallel Pentarnion coefficient search measurements

Executed on Windows 11 (NT 10.0 build 26300) with an AMD Ryzen Threadripper 9970X, 32 cores and 64 logical processors. The local build used GCC 16.2.0 from MSYS2 UCRT64 in CMake Release mode, with the ordinary native CVODES BDF backend. The process saw all 64 logical processors. `PENTA_TASK_WORKERS=4` capped the trial pool. Model, tolerances, changed literals and entry commands are in the [example README](../../examples/parallel-computing/parallel-pentarnion-coefficient-search/README.md).

## Repeated timing trials

Each run completed 256 ordinary solver calls in parallel and compared all rows with 256 additional serial solver calls in the same process. The additional setup solve is excluded from the parallel and serial clocks. The `tic`/`toc` measurements exclude native compilation. The first regular trial used a fresh cache directory. Its setup solve took 0.0246 s excluding compilation and its process wall time was 7.500 s. The repeated trial reused the generated cache and took 6.713 s for the process. The process difference includes startup, compilation and execution variation. It cannot estimate compilation time by subtraction.

A separate cold/warm two-worker mixed trial directly measured native compilation through `compile_info()`. The fresh project made one compiler attempt, which took 0.474 s. Its warm batch clock reported 1.569 s and the whole process took 5.578 s. The next process at the same path made zero compiler attempts, spent zero time compiling, reported 1.516 s for the batch and took 4.844 s overall. These clocks and counters are in [the compilation trials](compilation-trials.csv).

| Model | Workers requested / scheduler peak | First warm batch (s) | Repeat warm batch (s) | Rows/s across the two trials |
|---|---:|---:|---:|---:|
| Regular | 1 / 1 | 3.013 | 2.837 | 85–90 |
| Regular | 2 / 2 | 1.565 | 1.485 | 164–172 |
| Regular | 4 / 4 | 0.867 | 0.904 | 283–295 |
| Mixed | 1 / 1 | 2.932 | 2.874 | 87–89 |
| Mixed | 2 / 2 | 1.610 | 1.663 | 154–159 |
| Mixed | 4 / 4 | 0.939 | 0.923 | 273–277 |

For all regular trials the 256 parallel rows required 15,104 BDF steps and 22,018 RHS evaluations, exactly 59 steps per row. The mixed trials required 48,608 steps and 55,680 RHS evaluations, with 67–440 steps by row. All endpoint and per-row work comparisons passed. The serial comparison loop, including its assertions, took 3.198–3.906 s on the regular case and 3.235–4.069 s on the mixed case. The absolute measurements are workload- and host-specific. Other verification processes ran on the same workstation during part of the trial set. The scheduler peak is process-level occupancy. It is not a native backend thread-count claim. The indexed batch intentionally retains its typed results. It has no live result queue.

See [the trial data](trials-256.csv) for both repeats, including setup and whole-process times. The earlier one-worker full regular case exceeded a 240 s watchdog. Its process was terminated with no completed benchmark report. No historical implementation with a valid 10,000-row ordinary-callback run was measured for a direct before/after timing.

## Full indexed batch and serial comparison

The full mixed workload completed 10,000 parallel ordinary BDF calls and another 10,000 serial calls. Every row ID, endpoint and work counter agreed. The batch used two requested workers (observed scheduler peak two), took 79.736 s and recorded 1,898,750 steps and 2,175,000 RHS calls. The serial comparison took 140.993 s and the process wall time was 221.304 s. The full workload again ranged from 67 to 440 BDF steps per row.

The full regular workload likewise completed 10,000 parallel and 10,000 serial calls with identical row IDs, endpoints and work counts. Four workers were requested and the scheduler peak was four. The batch took 49.921 s and recorded 610,704 BDF steps and 910,911 RHS calls, with 59–64 steps per row. The serial comparison took 140.706 s and the process wall time was 191.227 s.

## Per-batch worker and payload measurements

An additional 256-row mixed trial on the build with `parbatchinfo` and `parstreaminfo` measured two requested, granted and peak participating workers for each operation. The indexed batch reported two admitted lanes, 192,896 tracked bytes retained at return and a 193,538-byte peak. It took 1.488 s. The durable stream took 1.511 s, admitted two lanes, ended with its queue drained, and had an observed queue high-water mark of one row under a capacity of 64. It retained 144 tracked bytes after draining, with a 2,102-byte peak. Both performed 48,608 steps and 55,680 RHS calls. Tracked payload excludes the process heap, solver scratch and checkpoint disk storage.

## Durable 10,000-row run

The first process used two workers and was stopped after 128 completed rows had been atomically committed. A fresh process resumed the same checkpoint at four workers. It consumed 9,872 new unique IDs, performed 1,875,001 BDF steps and 2,147,731 RHS evaluations, and reported 49.859 s for its resumed computation. The 313 atomic segments contained all 10,000 original IDs exactly once. A third process found zero new rows and performed zero solves. Editing only the imported ODE equation produced a nondestructive `R2720` naming `ODE model 'coefficient_flow'` before any solver call. A separate four-row smoke check also reopened the checkpoint in the same interpreter and received `exhausted` without publishing any prior row.

An independent serial solve for each of the eight coefficient profiles supplied the reference for every persisted row. The verifier matched both coefficients, all five endpoint coordinates, solver status, and exact per-row step and RHS counts using the original ID. Totals across all saved segments were 1,898,750 BDF steps and 2,175,000 RHS evaluations, matching the independently computed full indexed batch.

A repeat with the latest metrics also interrupted after 128 committed rows and verified all 10,000 rows. The resumed four-worker process admitted four lanes, reached four participating workers and delivered exactly 9,872 rows in 45.435 s. Its queue reached the configured 64-row high-water mark and drained to zero rows. Tracked retained task payload peaked at 50,078 bytes and ended at 288 bytes. The streamed row order differed between trials, so the two resumed subsets had different work counts. The aggregate step and RHS counts of the complete checkpoints agreed exactly.

The 64-row worksheet passed in the headless CLI and the Windows Qt offscreen harness. The first selected trajectory was delivered while the worksheet group was still active. The harness reported one live frame, one final plot and zero diagnostics. Headless inspection reported row 1 plotted on completion 1 out of 64.

A verification repeat with the rebuilt Windows CLI again committed 128
rows before interruption and consumed 9,872 after the restart. The resumed
execution took 48.993 s. The stream admitted four worker lanes, measured a
four-worker peak, filled its 64-row queue and reported 49,338 peak tracked
payload bytes. The independent serial verifier again matched all 10,000
committed rows. Changing which rows had committed changed the resumed work
count. The total work remained 1,898,750 BDF steps and 2,175,000 RHS
evaluations.
