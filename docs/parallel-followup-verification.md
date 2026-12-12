# Parallel computing verification

The tests below apply to the local parallel computing follow-up. The main scientific evidence and raw timing data are in [the benchmark report](../benchmarks/parallel-pentarnion-coefficient-search/README.md).

| Area | Verification |
|---|---|
| Collection axis | The language fixture exercises vector and row callbacks, omitted and named options, and incompatible axis/shape combinations. It runs the built-in help example that writes a checkpoint. |
| Exact integer collection | The language fixture checks zero, empty and singleton outputs, signed values around 2^53, both int64 endpoints, and a workspace save and reload. Its expected values use exact integers. Legacy real-matrix conversion is checked for representable and unrepresentable integers. |
| Checkpoint dependencies | The worksheet regression changes an ODE in a prior group through a chain of named helpers. Separate tests check a changed rounding mode, competing writers, malformed or obsolete files, and stream restart with a different worker count. |
| Worker allowances and native admission | Scheduler fixtures check deterministic one-slot overlap, cancellation before backend invocation, one-worker nesting, partial admission, and worker requests from 1 through 256 plus invalid 257. Actual Windows process affinity and Job Object CPU limits, Linux task affinity and cgroup v2 quota were exercised. |
| Independent limits | The ordinary BDF test reaches and rejects solve 65 under the default 64-solve limit. The raised limit runs all 65. The logical-row test schedules 10,000 rows with an admission budget of two tasks. |
| Chunking and state isolation | The first evaluator is held on a latch while a second starts enough work to pass the old window boundary. The test also checks worker settings across reused rows and writes two different qualified algebras without crossing their storage. |
| Streams | Fixtures use a capacity-one queue, check error collection and fail-fast row diagnostics, close a full queue, and verify committed rows are not published twice. The full process-interruption example verified all 10,000 committed rows against an independent reference. |
| Algebraic grouping | Matrix prefix tests use noncommuting matrices and verify operand order. The Pentarnion test asserts a nonzero associator and checks ordered left, ordered right and fixed-tree results against explicit brackets. |
| Worksheet and Jobs | Windows Qt offscreen tests cover live plot delivery before completion, source invalidation, cancellation keeping the last accepted preview, typed restoration, and distinct concurrent job metrics. The public 64-row worksheet also runs through the headless CLI. |
| Scientific workload | Both regular and mixed 10,000-row batches matched per-row serial endpoints and work counts. The repeated short benchmark has the one-, two- and four-worker cases. Cold and warm compiler measurements and the streamed payload and queue metrics are reported separately. |

The current Windows and Linux commands are in the [parallel programming guide](parallel-programming.md), [CPU admission note](parallel-cpu-admission.md), and [Linux sanitizer note](parallel-linux-sanitizers.md). The openable examples and interruption verifier are in [the coefficient-search project](../examples/parallel-computing/parallel-pentarnion-coefficient-search/README.md).

The process interruption test stops a worker process after a successful atomic segment becomes visible. It does not inject a crash at a specific byte of an atomic write. There is no same-input historical scheduler timing. Per-job native-admission wait duration and a complete Linux Studio build are outside the measured coverage. Linux sanitizer checks run the native scheduler, dispatch facade and synchronization tests.
## Final local checks

Windows 11 Release build completed. The focused CTest selection passed 21 of
21 targets in 19.68 seconds. The selection included one- and two-worker
language, scheduler, compiler cache, cyclic and native synchronization,
BLAS, parallel PDE and chaos, universal algebra, worksheet and Jobs tests.
The offscreen Studio startup exited successfully. All 20 existing parallel
and structured-research .p and .pw examples ran in isolated short-path
directories. A separate save/reload check preserved ordinary complex cells
and a 110-digit MPFR tensor with upward rounding.

On Linux, the integrated scheduler and synchronization fixtures passed 12
ASan/UBSan runs. The integrated scheduler passed the supported TSan build
with one and two workers. See the sanitizer note for scope and commands.
