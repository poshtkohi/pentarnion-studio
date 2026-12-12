# Optional ML tensors in Pentarnion Studio

The ML toolbox provides a separate resident tensor type for CPU and CUDA numerical work. Scripts use `mltensor` to transfer data to a device and `mlhost` to copy a value back to the Studio workspace. The toolbox is optional and loads on first use. [Runnable tensor project](../examples/machine-learning/ml-tensors/project.pprj)

## Public calls

| Call | Result |
|---|---|
| `mltensor(value[,options(device="auto",dtype="float64")])` | Copies a supported Studio scalar, matrix or native tensor into resident storage. |
| `mlinfo(t)` | Reports `dtype`, `device`, `rank`, `shape`, `elements`, `bytes`, `entry_kind`, `algebra_id`, `algebra_hash`, `basis`, `has_gamma` and `gamma`. |
| `mldevices()` | Reports `cpu`, `cuda_capable`, `cuda_count`, `auto_device` and the tested provider distribution in `backend`. |
| `mlto(t,"cpu")` or `mlto(t,"cuda:0")` | Transfers a tensor to the selected backend. An explicit CUDA request must succeed on that device. |
| `mlhost(t)` | Copies to the corresponding ordinary Studio value. |
| `mladd(a,b)`, `mlmul(a,b)`, `mlscale(a,s)`, `mlmatmul(a,b)` | Applies floating coordinate arithmetic on the resident device. |
| `mlreshape(t,shape)`, `mlsum(t[,axis[,keep_dimension]])`, `mlmean(t[,axis[,keep_dimension]])` | Reshapes or reduces the logical entries. Studio reduction axes are one-based. |
| `mlsync(t)` | Synchronises outstanding execution before an explicit correctness or timing check. |

```
matrix data = [2,-1,4;3,5,-2];
matrix weights = [7,1;2,3;-1,6];
mltensor resident = mltensor(data, options(device="cpu",dtype="float64"));
mltensor weighted = mlmatmul(resident,mltensor(weights,options(device="cpu")));
matrix prediction = mlhost(weighted);
assert(prediction(1,2)==23 && prediction(2,1)==33);
```

Logical indices refer to the same coordinate before and after transfer. The host packs ordinary row-major Studio matrices and column-major native tensors separately into the provider's contiguous row-major layout. Reshape uses that logical row-major order. A rank-zero tensor has one entry and an empty shape.

Omitting the device selects CPU. Choosing `auto` requests the best available device and reports the selection through `mlinfo`. Binary operations require matching devices and dtypes. Use `mlto` for a deliberate transfer. `int64` and `bool` support inspection, transfer, reshape and host conversion. Coordinate arithmetic and reductions require a floating dtype. Scalar and trailing-axis bias broadcasting can, for example, broadcast a rank-one bias of length three to a 2-by-3 tensor. Matrix multiplication requires rank-two real floating operands with matching inner extents. Algebra-valued scalar scaling, addition, multiplication and reductions act on real coefficients. Use `mlalgmul` to multiply resident algebra entries with their registered multiplication table. The [differentiable algebra guide](ml-differentiable-algebra.md) describes grouping, resident coordinates, trainable scaling and losses.

### Dtypes and exact values

Write the dtype as a literal string inside options(...) when supplying it. The checked dtype determines the Studio return type. The initial dtypes are `float32`, `float64`, `int64` and `bool`. Studio real and algebra values default to float64. Integer scalars and supported bigint tensors default to int64. A logical matrix defaults to bool. Int64 imports preserve all signed 64-bit values, including values greater than 2^53. Real sources can explicitly convert to int64 when every value is finite, integral and in range. A rank-zero int64 returns a Studio integer. Higher ranks return a bigint tensor up to the existing 4,096-element host limit. Larger int64 tensors can stay resident. Boolean imports require exact 0 or 1. A rank-zero bool returns 0 or 1, and rank-two bool returns a logical matrix by default. Ordinary native tensor recovery represents boolean entries as exact 0 or 1. Convert exact rationals and multiprecision values with an explicit Studio operation such as evalf before import.

The coefficients of a supported algebra entry retain their immutable definition fingerprint and basis order. Pentarnion family values also retain their gamma. An algebra coefficient is independent of the logical axes listed by `mlinfo`. Reshape and reductions operate on logical entries with all coefficients kept together.

Resident handles remain live while an alias references them. The default limits are 64 MiB per tensor and 256 MiB of retained ML storage per process. These limits are independent of native array limits. Use `mlhost` when you need a normal workspace value, in particular for serialization. A checked result with uncertain rank supports explicit `mlhost(t,"tensor")` or `mlhost(t,"scalar")` and execution verifies that form.

## Extension and release layout

The existing N-D toolbox illustrates the pattern. `src/modules/nd_api.h` defines its versioned C interface. `src/arrays/nd_module.cpp` loads its query from the host-selected module path. The language checker and interpreter bind the corresponding calls, and `module_inventory.cpp` supplies the IDE's Native Modules view. Native build, staging and installer rules handle the optional module binary.

For ML, the host resolves `penta_ml_query_v1` only on use. Sized C descriptors, fixed-width fields and opaque handles form the ABI. LibTorch objects, allocations and exceptions stay in the provider. The Windows Studio host can remain on MSYS2 UCRT64 while the provider uses the MSVC C++ ABI required by the official LibTorch distribution. A package contains one private provider and dependency variant, either CPU or CUDA. The CUDA variant can also execute on CPU. Core and first-paper packages omit ML.

Use the optional `ml` row in **Help → About Pentarnion Studio → Native Modules** to inspect file presence. `module_info()` and `module_info("ml")` report the same inventory. Loading validates the ABI. `mldevices()` checks device usability separately.

## Contract for Task 2

Bind model input shapes against the type and logical metadata of `mltensor`. Keep three cases distinct in static schemas. A scalar has known rank zero. Unknown rank means the checker will obtain the shape at runtime. A variable batch extent is one axis of a known-rank model input with an explicit constraint. Runtime tensor descriptors always carry concrete extents.

A model operation should check dtype, allowed device, logical dimensions and the entry algebra before executing. It can retain model intermediates on the device and move data only at an explicit boundary. Preserve the algebra descriptor and gamma when a model operation is defined on its real coordinate channels. Use capability bits at the C boundary for newly added commands. Add model binding, training, optimiser, or interchange contracts in their own milestones.

## Acceptance checks

The focused executable `penta_ml_tensor_language_tests` accepts a mode and a module directory. `core` checks the ordinary interpreter, the two inventory calls, and the absent-provider diagnostic. `cpu` checks both floating dtypes, exact int64 transport, bool transport, independent matrix and 3-D tensor coordinates, algebra metadata, error paths and handle cleanup. `cuda-optional` returns 77 when the provider and CPU checks pass but no usable device is present. `cuda` requires actual CUDA execution and exits with failure if the requested device is unavailable or the backend falls back.

The same checked CPU and CUDA operations run a real matrix product and explicitly synchronise on the selected device. Expected matrix coordinates are computed independently and the CPU/CUDA comparison uses absolute tolerances of 1e-12 for float64 and 1e-5 for float32 on this small fixture. The test also checks residency before copying the result back. These tolerances describe the fixture rather than arbitrary model workloads.

## Build and verify release profiles

Build each selection in a separate directory. Configure the Studio host with the ordinary project toolchain. Enabling ML then configures and builds the provider independently. The Windows provider requires an x64 Visual Studio C++ installation and the official Windows x64 LibTorch SDK. The accepted distributions are CPU-only 2.10.0 and CUDA 12.8 2.10.0. Pass the original PyTorch v2.10.0 license alongside the extracted SDK. The Windows distribution URLs and verified SHA-256 digests are recorded in [the LibTorch lock file](../third-party/libtorch.lock.json). An `OFF` build needs neither input. CUDA-capable releases also support CPU execution.

From the project root in PowerShell, provide the three paths used below through `$CpuSdk`, `$CudaSdk` and `$TorchLicense`:

```powershell
$env:PATH = "$PWD/third-party/windows-deps/ucrt64/bin;C:/msys64/ucrt64/bin;$env:PATH"

cmake --preset windows-release -B build/windows-ml-off -DPENTA_ML_PROFILE=OFF
cmake --build build/windows-ml-off --target penta_deploy penta-run penta_ml_tensor_language_tests --parallel 3
$env:QT_QPA_PLATFORM = "offscreen"
ctest --test-dir build/windows-ml-off -R "ml_tensor_core_only|source_assistance_and_modules" --output-on-failure
& build/windows-ml-off/bin/penta-run.exe examples/core-programming/language-foundations/main.p
$started = Start-Process -FilePath build/windows-ml-off/bin/pentarnion-studio.exe -ArgumentList "--smoke-test","--no-session" -Wait -PassThru -WindowStyle Hidden
if ($started.ExitCode -ne 0) { throw "Core Studio startup failed." }

cmake --preset windows-release -B build/windows-ml-cpu -DPENTA_ML_PROFILE=CPU "-DPENTA_LIBTORCH_ROOT=$CpuSdk" "-DPENTA_ML_TORCH_LICENSE=$TorchLicense"
cmake --build build/windows-ml-cpu --target penta-run penta_ml_tensor_language_tests --parallel 3
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/deploy-built-windows.ps1 -BinDirectory build/windows-ml-cpu/bin -ProjectRoot . -MsysRoot C:/msys64
ctest --test-dir build/windows-ml-cpu -R ml_tensor_ --output-on-failure
& build/windows-ml-cpu/bin/penta-run.exe examples/machine-learning/ml-tensors/tensor-devices.p

cmake --preset windows-release -B build/windows-ml-cuda -DPENTA_ML_PROFILE=CUDA -DPENTA_ML_STRICT_CUDA=ON "-DPENTA_LIBTORCH_ROOT=$CudaSdk" "-DPENTA_ML_TORCH_LICENSE=$TorchLicense"
cmake --build build/windows-ml-cuda --target penta-run penta_ml_tensor_language_tests --parallel 3
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/deploy-built-windows.ps1 -BinDirectory build/windows-ml-cuda/bin -ProjectRoot . -MsysRoot C:/msys64
ctest --test-dir build/windows-ml-cuda -R ml_tensor_ --output-on-failure
& build/windows-ml-cuda/bin/penta-run.exe examples/machine-learning/ml-tensors/tensor-devices.p
```

A designated CUDA hardware run uses `PENTA_ML_STRICT_CUDA=ON`. For a CUDA-capable build in a general CI job, leave it off so device absence is recorded as a skipped CUDA test after the CPU checks. On a compatible Linux system use the same configure flags with the `linux-release` preset and matching Linux LibTorch distribution. The Linux executable names omit `.exe`. Use the ordinary Linux host targets without the Windows deployment script.

The optional component can be exposed in a clean staging prefix without installing Studio itself:

```powershell
cmake --install build/windows-ml-cpu --prefix build/ml-stage-cpu --component ml_toolbox
cmake --install build/windows-ml-cuda --prefix build/ml-stage-cuda --component ml_toolbox
Get-Content build/ml-stage-cpu/bin/modules/ml/ml-runtime.json
Get-Content build/ml-stage-cuda/bin/modules/ml/ml-runtime.json
Test-Path build/windows-ml-off/bin/modules/ml
objdump -p build/windows-ml-off/bin/penta-run.exe | Select-String "DLL Name"
objdump -p build/windows-ml-off/bin/pentarnion-studio.exe | Select-String "DLL Name"
```

The native provider and its dependencies belong under `bin/modules/ml`. The core check expects that directory to be absent. The core host imports are ordinary Studio dependencies, so the PE dependency listings should contain no LibTorch or CUDA DLLs. Overlay the optional component onto a copy of the ordinary scientific payload for the full integration fixture, including its existing numerical and symbolic modules. For that combined staging prefix, use `penta_ml_tensor_language_tests cpu <prefix>/bin/modules` or `penta_ml_tensor_language_tests cuda <prefix>/bin/modules` with the corresponding configured test executable.

### Production Windows installer

Use the actual distribution workspace described in [installer-code/REBUILD_THE_INSTALLER.txt](../installer-code/REBUILD_THE_INSTALLER.txt). Add the appropriate arguments to that builder's complete invocation. Supply the Studio host binaries rebuilt from this milestone and the existing runtime, compiler, and release inputs. The historical frozen host remains available to reproduce its original release.

| Product selection | Additional arguments |
|---|---|
| Normal core/scientific distribution | `--release-profile scientific` |
| First-paper distribution | `--release-profile first-paper` |
| CPU ML distribution | `--release-profile ml-cpu --ml-payload <build>/bin/modules/ml` |
| CUDA ML distribution | `--release-profile ml-cuda --ml-payload <build>/bin/modules/ml` |

Use `--release-modules a,b` for an explicit release selection and a new installer output directory per build. The ML payload contains the chosen private runtime, manifest and notices. Keep the CUDA installer's `.bin` slices beside its `.exe`. The builder lists each slice in `release-identity.json` and `SHA256SUMS`. CPU and scientific installers use a single executable. Preserve the application's owned-file handoff on an upgrade or profile switch. Staging and running the numerical fixture establish payload behavior separately from clean install, upgrade and uninstall checks. Run the release-profile PE and inventory regression with the real runtime directories using the command in [the installer README](../installer-code/README.txt).

### Validation on Windows x64

| Check | Result |
|---|---|
| Core interpreter and IDE | OFF configured without the SDK. The Native Modules test and the two core language checks passed, including missing-toolbox reporting and continued execution of ordinary math. The core installation had no private ML directory. |
| Desktop and host dependencies | Core startup and staged CPU and CUDA startup opened the example project offscreen. Both staged desktops started with only Windows directories on `PATH`. The CLI and desktop had no direct LibTorch or CUDA imports. |
| Release dependency audit | The scientific and first-paper profiles omitted the private runtime. The staged CPU and CUDA profiles passed file-inventory and PE closure checks, including 148 and 291 direct and delayed import edges respectively. |
| Tensor language regressions | The real CPU payload passed 21 checks. Strict CUDA passed 23 checks. Optional CUDA returned skip code 77 on the CPU payload. Hiding the GPU from the CUDA payload made the strict check fail with the expected usable-device diagnostic. |
| CPU private payload | The CMake staging target assembled the provider, CPU LibTorch 2.10.0 runtime and notices. The Studio CLI ran the example with LibTorch libraries loaded only from the private module directory. |
| CUDA private payload and hardware | The CMake staging target assembled the CUDA 12.8 variant of LibTorch 2.10.0. The Studio CLI ran the example and synchronized float32 and float64 kernels on an NVIDIA RTX PRO 4000 Blackwell with driver 595.97 and compute capability 12.0. CUDA results were copied back and compared with the CPU result. |
| Clean CPU installer fixture | The production Inno Setup scripts installed the current Studio CLI and real CPU payload to an isolated directory. With Windows alone on `PATH`, the installed CLI ran the example and returned `[8, 23; 33, 6]`, mean `32.5` and its quaternion result. Uninstall preserved the example in its writable location. |
| Clean CUDA installer fixture | The production Inno Setup scripts installed the Studio CLI and the real CUDA payload in isolation. The installed CLI ran the example on cuda:0 with Windows alone on PATH. Uninstall preserved its writable data. |
| Real installer profile switch fixture | CUDA to CPU passed with both real payloads. The sample ran on CUDA before the switch and CPU after it. The test checked removal of CUDA-only DLLs, the old runtime's backup hash and preservation of workspace and unrelated files. |
| Installer ownership regression | A separate fixture with small test DLLs exercised CUDA to CPU to core and rejection of a changed stale file. |

The install fixtures use the production Inno scripts, the rebuilt command-line host and isolated directories. Full production installer sealing, a clean Windows 10 VM and Linux execution were outside this verification. The ML runtime does not need Python. The existing Windows installer-authoring utilities still use it.
