# Parallel Pentarnion coefficient search

This project integrates a five-coordinate Pentarnion ODE with the ordinary BDF solver and a user-written callback. The script and worksheet both import `coefficient-model.p`. Every typed result carries the original row ID, the two coefficients, solver status, all five terminal coordinates, and the measured BDF step and right-hand-side counts. Rows 1–4 also keep their sampled scalar trajectories. The other rows retain only the summary.

- `analytic-smoke.p` compares eight rows with the serial callback and the analytic solution (P(t)=e^{-kt}P(0)). It requests one and two workers with different scheduling and grain.
- `search.p` integrates 10,000 rows over (0\le t\le1), then compares every result to a fresh serial computation by original row ID. The mixed workload uses the ordered commutator `i*state-state*i` and includes faster-decay cases. Set `mixed=0` for the regular analytic workload. The comparisons use a squared coefficient-norm threshold of `1e-18` for serial agreement and `1e-14` for the analytic formula. Both runs also require identical BDF step and RHS evaluation counts for each row.
- `search.pw` consumes a bounded stream of 64 typed rows and generates a figure from the first selected scalar trajectory to arrive. The running worksheet keeps consuming later rows after producing the figure.
- `resumable-search.p` demonstrates indexed checkpointing for 24 rows using `parcheckpoint`. Run it twice from the same directory. Its checkpoint is `coefficient-search.json`.
- `live-resumable-search.p` consumes a 10,000-row mixed batch and commits consumed successes in segments of 32. Restart from the same directory and path to receive the remaining IDs. The manifest is `live-coefficients.json`, and the committed row segments are in `live-coefficients.json.rows`. To start intentionally with different model settings, choose a fresh path.

The equations use the Pentarnion algebra at γ = 1. The integration ends at (t=1), and each trajectory in the example describes only that interval. Both workloads use BDF with `rtol=1e-9`, `atol=1e-11` and a sample interval of `0.125`. The parallel seed is `637`. The coefficient generator is deterministic by row ID.

From the repository root on Windows, run the built commands below. On Linux, use the same arguments with the Linux build's `bin/penta-run`.

```powershell
$run = '.\build\windows-release\bin\penta-run.exe'
$examples = '.\examples\parallel-computing\parallel-pentarnion-coefficient-search'
& $run "$examples\analytic-smoke.p"
& $run --headless-figures "$examples\search.pw"
& $run "$examples\resumable-search.p"
& $run "$examples\resumable-search.p"
& $run "$examples\search.p"
& $run "$examples\live-resumable-search.p"
```

To repeat the performance experiment, make copies of `search.p` in the same project folder and change only the literals `mixed` and `workers`. Keep `rows_to_search=10000` for the full case or set it to `256` for a shorter timing run. Run each case twice with the same release binary and record both reported numerical durations and the process wall time. The initial setup solve is reported separately from the warm batch. The setup value follows Studio's `tic`/`toc` definition, which excludes native compilation. A fresh project without `.penta-cache` gives a cold process measurement. The serial measurement includes the per-row validation against the batch, so its ratio to the parallel elapsed time is not a pure solver speedup.

To repeat the interrupted-process check, choose a new output directory. The verifier launches a two-worker process, terminates its own child after the third atomic commit becomes visible, and restarts at four workers. It checks that the resumed consumer publishes only the uncommitted IDs and that all original IDs appear once across the saved segments. It then runs the eight distinct coefficient profiles serially, compares the two coefficients and all five endpoint coordinates by ID, and checks the exact solver work counts for every saved row.

```powershell
& "$examples\run-interrupted-example.ps1" `
    -Executable (Resolve-Path $run).Path `
    -RunDirectory (Join-Path (Get-Location) 'coefficient-search-restart-results') `
    -Rows 10000
```
