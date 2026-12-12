# Linux parallel-runtime sanitizer checks

Run the standalone checks from the source checkout using Bash, a C++20 compiler with its Linux sanitizer runtimes, and GNU coreutils.

    bash tools/test-parallel-linux-sanitizers.sh

Pass `asan-ubsan` or `tsan` to run one mode. Set `CXX` to choose a compiler or `PENTA_SANITIZER_REPETITIONS` to choose 1–20 repetitions per setting. The script stops on the first failed build, timeout, or sanitizer finding.

Each mode builds the production scheduler and runs the scheduler/legacy numerical facade and synchronization tests with one worker and with a request for up to four workers. Available CPUs cap that request. The scheduler tests exercise pinned stackful suspension, nested work, cancellation, deadlines, dependency cycles, callback isolation, bounded admission, and native reservations. The synchronization test exercises channels, atomics, scoped mutexes, condition wakeup and cancellation, semaphore/event behavior, and team barriers.

AddressSanitizer is informed of each POSIX stack switch and of stack retirement. ThreadSanitizer is informed which logical fiber is running on the pinned worker. The ordering on each worker is preserved as it is when running on that worker without instrumentation. Other workers still run concurrently. [Compiler-rt AddressSanitizer fiber interface](https://github.com/llvm/llvm-project/blob/main/compiler-rt/include/sanitizer/common_interface_defs.h) · [Compiler-rt ThreadSanitizer fiber interface](https://github.com/llvm/llvm-project/blob/main/compiler-rt/include/sanitizer/tsan_interface.h)

These checks target the parallel scheduler, native dispatch facade, and synchronization layer. The complete interpreter, Qt Studio application, and scientific plug-ins are outside the standalone sanitizer build.


## Verified on 23 November 2026

The checks ran in a Debian 12.15 x86-64 Linux guest under portable QEMU 11.1.0. The kernel was 6.1.0-56-cloud-amd64 and the compiler was GCC 12.2.0 (Debian 12.2.0-14+deb12u1). The guest had three CPUs, so the four-worker request ran with up to three workers.

| Sanitizer | Scheduler and native facade | Synchronization | Total |
| --- | ---: | ---: | ---: |
| AddressSanitizer + UndefinedBehaviorSanitizer | 6 passed | 6 passed | 12 passed |
| ThreadSanitizer | 6 passed | 6 passed | 12 passed |

Each cell represents three repetitions with one worker and three with the higher worker setting. Both invocations returned exit code 0. The default AddressSanitizer stack-use-after-return and leak checks were enabled. Neither run used suppressions.

The unannotated AddressSanitizer baseline reported a stack-buffer overflow after a context switch. It also warned that it was ignoring a no-return notification because it still believed the old stack was active. The annotated run passed the previously failing path. GCC still prints its generic warning about partial `makecontext`/`swapcontext` support. The final runs produced no AddressSanitizer, UndefinedBehaviorSanitizer, or ThreadSanitizer findings.


## Follow-up verified on 24 November 2026

The repository's ASan/UBSan driver ran against the integrated scheduler, CPU
capability query, thread budget and synchronization sources. All 12 runs
passed on Debian 12 with GCC 12.2. Each binary ran three times at requested
caps of one and four. The three-CPU guest limited the four-worker request
to three. GCC emitted its usual context-switch support notice.

The integrated scheduler also passed TSan with one and two effective workers
using the repository's optimization and non-PIE flags. An alternate debug
TSan build timed out under guest emulation without a race report. The
production test binary and supported flags completed. These checks used the
standalone runtime fixtures.
