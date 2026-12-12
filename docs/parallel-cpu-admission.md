# CPU limits and native admission

`threads(n)`, parallel job worker settings, and the Research Explorer accept a
worker request of 0 for automatic selection or 1–256 for an explicit upper
bound. The scheduler clamps the request to the process capacity. A child group
also respects its parent's ceiling. The Research Explorer records the chosen
request in the generated source. It adapts explicit solver options to the
supported native ABI so existing binaries continue to accept up to 64 workers.

The process capacity is calculated on first use. It takes the lowest available
limit from online logical processors, the process affinity, a known CPU quota,
the optional `PENTA_TASK_WORKERS` environment cap, and Studio's 256-worker limit.
`parallel_info()` reports `host_processors`, `process_affinity`, `quota_workers`,
`environment_limit`, and `scheduler_capacity`. A zero optional field means the
constraint is absent or unavailable. Fractional CPU quotas are rounded down
with a minimum of one worker. Set `PENTA_TASK_WORKERS` before launching Studio
to choose a smaller cap. Changes to affinity or quota take effect at restart.

On Linux, Studio reads the initial thread affinity and walks the visible CPU
cgroup hierarchy. It reads `cpu.max` on cgroup v2 and
`cpu.cfs_quota_us`/`cpu.cfs_period_us` on v1. Limits in ancestors hidden by the
cgroup namespace are unavailable to the process. [Linux cgroup documentation](https://docs.kernel.org/5.10/admin-guide/cgroup-v2.html)

On Windows, Studio reads processor groups, the process affinity mask where
available, process CPU sets where exposed, and the queryable job object's
affinity and CPU rate controls. Weight-only job scheduling provides no hard
quota. A nested job's ancestor limits may be unavailable through the process's
anonymous job query. [Processor groups](https://learn.microsoft.com/windows/win32/procthread/processor-groups) · [Job CPU controls](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_cpu_rate_control_information) · [Job queries](https://learn.microsoft.com/en-us/windows/win32/api/jobapi2/nf-jobapi2-queryinformationjobobject)

A native caller admits only its selected allowance. It receives the capacity
available on admission, which can be smaller than either the request or the
process limit. Small automatically selected operations and native serial
operations can reserve one slot while other owners use the rest. Numerical
operations inside a scheduled task normally run on its existing slot.
Set `spare_workers=1` in `discover` or `verifyexperiment` to let its outer
numerical dispatch borrow currently idle workers within that task group's
allowance. Queued language tasks and waiting native callers have priority.
The dispatch starts immediately on its own slot if helpers are unavailable,
and each numerical callback still runs within its assigned slot. The global
`native_waiting` count shows callers waiting for capacity. A request cancelled
or timed out before admission does not call the backend. The callback lease
returns its slots on both normal and exceptional exits. Observed numerical
participation and peak activity remain separate from requested and granted
worker counts.
