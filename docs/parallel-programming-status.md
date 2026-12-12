# Parallel programming implementation status

## M1 – Scheduler and native compatibility

Windows-tested. Studio uses one lazily grown local scheduler and shared CPU admission for ordinary interpreter work and existing numerical kernels. Pinned language activations release the compute slot while suspended. Synchronous native dispatch preserves callback ownership until the original ABI call returns. Compiler work is bounded and same-key compilation is shared by interested callers. The Linux ucontext path passed AddressSanitizer/UndefinedBehaviorSanitizer and ThreadSanitizer runs in a three-vCPU Debian guest.

## M2 – Ordinary language tasks and values

Windows-tested through the interpreter. Two ordinary user functions reached a rendezvous on different workers before either could return. Tasks retain the source and run with separate environments and random engines. Captured arrays share immutable storage. Typed handles preserve ordinary and exact results. Explicit synchronization resources carry identity and scoped mutex guards cannot be handed to another task.

## M3 – Indexed and structured work

Implemented typed futures, scoped task groups, continuations, single/all/first waits, ordered batches, completion sequences, disjoint arrays and rectangular collapse. The disjoint checker covers integer elements, rows, columns, checked row or column slices, and exact rectangular index pairs. It diagnoses aliases and unsafe captured mutations. Independent batches have bounded admission. The language builds dependencies by submitting a continuation against an existing future. A separate arbitrary dependency-graph construction API remains outside the tested surface.

## M4 – Scientific algorithms and numeric context

Implemented stable indexed map/filter, ordered and fixed-tree reductions, a completion-order fast reduction, ordered scans and a private-bin parallel histogram. The tests and examples exercise ordinary, native ODE, Ceres, algebra-valued, exact and multiprecision calculations. Aggregate interpreted operations, output, retained payloads, ODE solve counts and task admissions are bounded. The invocation tracks native work for compiled functions and the integrated ODE paths that expose RHS, Jacobian or derivative callbacks. Channel and explicit shared payloads count against both the invocation and the tracked process-wide quota. Native backend allocations and work that the libraries do not expose remain outside these counters.

## M5 – Communicating tasks

Implemented logical mutex ownership, scoped shared data, conditions, sequentially consistent integer/Boolean atomics, capacity- and byte-bounded channels, events, semaphores, and fixed-membership team barriers. One-worker native and language tests cover suspension and bounded communication. Desktop and native callbacks use restricted non-suspending boundaries. The scheduler and synchronization suites passed repeated single-worker and multi-worker Linux sanitizer runs.

## M6 – Background jobs and checkpoints

The Background Jobs panel shows the worker limit, job state, completed/known indexed work, task-state counts, interpreter operations, reported native work units and compilation time, and current and peak tracked payload. Counts belong to the job and its descendants. They exclude unrelated foreground work. Payload tracking covers reserved data rather than total process memory. Native-library allocations and per-job OS CPU timing remain outside the panel.

A failed worksheet cell cancels the jobs it launched. The panel retains each successful job's originating source revision. Saving copies a bounded typed result into the worksheet. Reopening shows history without executing the source. Restore Result explicitly binds the decoded value in the owning worksheet. The Windows round-trip tests cover integers above binary64's exact range, rationals and multiprecision values. The independent-batch checkpoint persists larger supported result sets, uses guarded atomic updates, and validates source, context and stream settings.

Completed job history keeps a summary and, when available, the bounded typed result. The full result and buffered job output are retained by live language handles. A job without a handle still runs to completion and releases its full result when the work ends, even if the session is idle. The history entry remains available for inspection and restore.

## M7 – Examples, verification and benchmarks

Ten .p scripts and ten matching .pw files cover indexed work, user-algebra ODE ensembles, fits, channels, shared state, conditions, teams, exact/MP tasks, background jobs and checkpoints. The headless runner and offscreen desktop tests exercise the real runtime. Windows benchmark families B1–B9 have reproducible drivers, raw rows and notes for the measured cases. Tiny tasks and the bounded pipeline were slower than their serial equivalents on the tested host. The larger ordinary and scientific batches benefited from multiple workers on the same host. More detailed threshold, matrix bandwidth and desktop rendering measurements are still open. The [Linux sanitizer checks](parallel-linux-sanitizers.md) passed 12 ASan/UBSan and 12 TSan runs. This Linux coverage includes the scheduler, legacy native dispatch and synchronization. The complete interpreter and Qt application were verified on Windows for the covered workflows. The acceptance catalogue still has broader backend-specific cases and profiling scenarios beyond these tests.

The Figures dock has a dedicated editor host in the Scripts layout. Offscreen resize coverage verifies both drag directions while the Project width remains fixed. Startup, figure floating/redocking and saved worksheet history are tested separately.
