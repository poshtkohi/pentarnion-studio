# Parallel programming in Pentarnion Studio

Open the projects in `examples/parallel-computing/parallel-programming`, `examples/parallel-computing/structured-parallel-research` or `examples/parallel-computing/parallel-pentarnion-coefficient-search`. The last project uses a user-written five-coordinate ODE and the ordinary CVODES BDF solver. Its script and worksheet share the same coefficient generator.

## Indexed collections

`parmap(@f, input, options(workers=4,schedule="guided",grain=16,seed=39))` returns a typed batch. `parat(batch,n)` uses a one-based input index and keeps the type and schema of the callback result. `parstatus` gives the terminal state and completion sequence. `parnext(batch[,afterCompletion])` returns the one-based row of the next completion or zero. `parbatchinfo(batch)` reports logical rows, scheduler admissions, requested and granted workers, observed current and peak scheduler activity, execution seconds and tracked payload statistics. `parmap` retains its results until the batch is released.

- The default axis, `"vector"`, accepts ranges, row or column vectors and typed tensors. A tensor enumerates its scalar entries in column-major order. `axis="rows"` passes one 1-by-N matrix per row. A checked callback must accept the resulting scalar, matrix or qualified algebra type.
- Static scheduling gives each worker a contiguous partition and processes that partition in blocks of at most `grain`. Dynamic scheduling pulls blocks of up to `grain` from a shared cursor. Guided scheduling starts with larger blocks when work remains and shrinks to `grain` or the tail. Dynamic and guided workers obtain their next block as they finish the previous one.
- A fixed seed is split by the original row number. Scheduling and restart therefore leave a row's initial RNG stream unchanged. The worker's iterator, function locals and timer are private to each row. Explicit channels and synchronization resources retain their shared semantics.
- `error="stop"` drains admitted lanes and reports the first detected failure. `error="collect"` keeps individual failures for inspection. Invocation-wide budget failures and owner cancellation still end the operation.
- `parvalues` preserves the legacy scalar matrix result. For integer callbacks it rejects values that cannot be represented exactly as binary64. Declare `tensor gathered=parvalues_exact(batch);` for a lossless, one-based bigint tensor. Complex and existing exact and multiprecision scalars use their own tensor entry types and the existing precision tensor size limits. Indexed exact values survive `save` and `load`.
- `parfilter` preserves input order. Use `tensor selected=parfilter_exact(@predicate,input);` for an integer range or a typed tensor, preserving the entry kind in a rank-one result. Empty exact collections keep their entry kind. A typed zero-length collection has no valid one-based element.

`parfor (n=1:rows, options(workers=4,grain=4)) { out(n,:)=row_value; }` writes a preallocated real, Pentarnion or qualified algebra matrix. Linear writes and checked two-axis writes also support homogeneous tensors. Selectors must give different iterations disjoint locations. For a given output the disjoint axis cannot change, and a worker cannot read that output. Rectangular `collapse=2` accepts independent integer ranges. Studio publishes the working copies only after the worker scopes join successfully. Use `parmap(...,options(error="collect"))` when partial results are required.

## Reductions and scans

`parfold(@combine,batch,initial)` is the ordered left fold. `mode="ordered_right"` places the initial value on the right and associates from that end. `mode="fixed_tree"` pairs adjacent operands, starting with the initial value as the first leaf. An unpaired leaf advances unchanged. `mode="fast",reorder=1` authorizes both regrouping and permutation in completion order. Use that contract only when both are mathematically acceptable. Floating-point addition can round differently across groupings, and a nonassociative product requires an explicit grouping.

`parscan` returns inclusive prefixes by default and exclusive prefixes with `options(mode="exclusive")`. Both use left-ordered evaluation. `parscan_batch` returns typed prefixes such as matrices and `parscan_exact` returns a tensor of exact, complex or multiprecision scalars. With `associative=1`, the caller guarantees a pure associative reducer. The parallel scan computes block summaries and then the prefixes within each block. It preserves operand order. Changing the worker count does not change the block grouping. An explicit `grain` changes block grouping and can change rounding. All scan forms return zero prefixes on empty input. An exclusive singleton returns the initial value.

## Live results and restart

```text
stream<integer> results=parmap_async(@(integer row_id)=>row_id*row_id,1:10,
    options(workers=2,grain=2,queue=3,seed=39));
record progress=parstreaminfo(results);
while (1) {
    record item=parreceive(results,options(timeout=10));
    if(item.state=="exhausted"){break;}
    assert(item.state=="succeeded",item.error_message);
    display(item.row,item.value);
}
parclose(results);
```

Each successful `parreceive` transfers the value once. Its record contains `row`, `completion`, `state`, `error_code`, `error_message`, and `value` on success. A timeout affects the wait only. Cancellation and exhaustion are separate states. Stream handles belong to the script or worksheet execution that opened them. Closing discards unread values, cancels unfinished lanes and joins them. Leaving an owning scope also closes streams, including streams whose queue is full. Queue capacity bounds unread results. A worker can hold its current row while it waits for a slot. A caller retaining delivered values uses its own workspace storage.

Pass `ordered=1` to receive rows in input order while workers continue executing concurrently. The queue reserves space for the next required row and bounds how far workers can run ahead. With `error="collect"`, an unsuccessful row appears at its input position. With the default error policy, receiving that row closes the stream. In checkpointed streams, already committed rows are skipped. Use the default completion order when later results should be available immediately.

For replay-safe callbacks, pass `checkpoint="search.json",checkpoint_every=32`. The signed-integer range and the checked callback, its transitive model bodies, captures, algebra, directory and seed form the manifest. Studio writes consumed successes in atomic, numbered segments, flushing early at an 8 MiB serialized payload cap, in `search.json.rows`. Keep the manifest and sidecar directory together. Reopen with the same scientific inputs and any worker count, grain, queue capacity or schedule. The stream skips committed row IDs and `parstreaminfo(results).restored` reports their count. The consumer starts with the next uncommitted row. Explicit close and exhaustion flush consumed successes. Abrupt interruption can repeat published rows from the uncommitted segment or results that were still queued. The committed segment is the authoritative result store. If the process stops after a segment commits and before the consumer performs a downstream action, the row remains in that segment. Use its stable row ID as the downstream publication key. A failed row is retried on restart. Use a new path if a coefficient, a model or another manifest dependency changes.

`parcheckpoint(@f,input,"batch.json",options(seed=39))` remains the synchronous indexed API. It restores typed values for committed rows and computes the missing rows. A new-format checkpoint refuses older files that lack semantic dependency checking. It leaves the older file in place. Keep user callbacks independent of external mutable data with side effects.

## Limits, jobs and plots

`parlimits()` reports the current allowances. `parlimits(options(rows=10000,solves=10000,operations=25000000,admissions=128))` changes the selected allowances for the current foreground invocation. Specify these settings in the worksheet group that starts the work, or before starting a background job that needs them. The defaults are 4,096 logical rows per collection, 64 ODE solves, 1,000,000 language operations and 4,096 admitted scheduler tasks. Explicit maxima are 1,000,000 rows, 100,000 solves, 100,000,000 operations and 65,536 task admissions. An explicitly constrained embedding can set a tighter ceiling. The separate outstanding-task and queue caps still apply. Native work, output bytes and retained solver/workspace data have separate limits. `options(timeout=seconds)` sets a wall deadline for the parallel operation. Native work already executing reaches cancellation at its backend's cancellation points.

`threads(0)` uses the detected allowance. Requests from 1 through 256 specify an upper bound and may be clamped by process affinity, quota, the environment or a parent group. See [CPU capability and native admission](parallel-cpu-admission.md). Older ABI modules retain their smaller limits. `parallel_info()` exposes the effective scheduler allowance and the underlying native execution fields.

`background(@f,args...)` submits an independent Studio-owned job. Job inspection shows queued, running and waiting scheduler tasks, planned logical rows, finished rows, per-row failures and cancellations, and unread results. The measured worker request, grant, currently active and peak activity refer to the most recent map or loop's scheduler group. The queue depth is summed over the job's open streams and the high-water mark is for one queue. Tracked retained bytes cover reserved inputs and outputs, including communication payloads. They exclude native workspaces, fiber stacks and allocator overhead. Peak bytes from `parbatchinfo` and `parstreaminfo` refer to the current invocation's tracked payload budget. Compilation time is summed where reported by the backend. The waits for child task scopes and for producer queue capacity are summed over instrumented waits. They can overlap wall time and each other. The process-level `parallel_info().native_waiting` counter counts callers currently awaiting native admission. There is no per-job native-admission duration in this build.

Worksheet code can plot a received trajectory with normal figure commands. The execution worker sends immutable, coalesced figure actions to the worksheet owner. The GUI renders them before the calculation finishes. Editing an upstream dependency or starting a new run supersedes the prior provisional plot, while an unrelated later edit keeps a current plot. Reopening a worksheet restores saved outputs and job records. The **Restore Result** action adopts a saved typed job result as `job_result_<id>` when it fits the archive and its algebra matches.

## Reproduction

- Windows PowerShell, after setting up the repository's MSYS2 UCRT64 dependencies: `cmake --build build/windows-release --parallel 3`. Set `QT_QPA_PLATFORM=offscreen` to run headless widget tests.
- Linux with the repository's native dependencies: run `./tools/build.sh` for the supported build path and `./tools/test-parallel-linux-sanitizers.sh` for sanitizer coverage of the scheduler/synchronization fixtures.
- Windows CTest: `ctest --test-dir build/windows-release --output-on-failure -R "task_|parallel_|worksheet_gui|background_jobs_panel"`.
- Full scientific search from the repository root: `build/windows-release/bin/penta-run.exe examples/parallel-computing/parallel-pentarnion-coefficient-search/search.p`. Set `mixed=0` for regular decay, or `mixed=1` for the mixed-cost model. Set the requested workers in the script. The example compares every result, accepted step count and RHS evaluation count with the serial calculation.
- Worksheet smoke: `build/windows-release/bin/penta-run.exe --headless-figures examples/parallel-computing/parallel-pentarnion-coefficient-search/search.pw`. The example defaults to 64 rows. Change its row count to 10,000 for the full live worksheet workload.

See [the measured coefficient searches](../benchmarks/parallel-pentarnion-coefficient-search/README.md) and [Linux sanitizer verification](parallel-linux-sanitizers.md).
