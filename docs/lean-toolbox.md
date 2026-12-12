# Optional Lean 4 proof toolbox

The checker starts the private Lean executable from `bin/tools/lean/bin`.
The compiler finds its standard library in `bin/tools/lean/lib/lean`.
The single additional `LEAN_PATH` directory is
`bin/tools/lean/proof/lib/lean`. It holds the compiled Mathlib imports and
`PentarnionProof`. The bundle includes the readable support source and the
kernel smoke proof in `proof/source`. Checking uses Lean directly and needs
no Lake, elan, user cache, Studio desktop, ML provider or CUDA.

## Build profiles

The Lean selection is independent of `PENTA_ML_PROFILE`. You can enable
Lean in an existing build that has no staged Lean bundle. Use a separate
build directory to keep both a Lean-enabled and a Lean-free image.

| Profile | CMake selections |
|---|---|
| Core | `PENTA_BUILD_LEAN=OFF`, `PENTA_ML_PROFILE=OFF` |
| ML only | `PENTA_BUILD_LEAN=OFF`, `PENTA_ML_PROFILE=CPU` or `CUDA` |
| Lean only | `PENTA_BUILD_LEAN=ON`, `PENTA_ML_PROFILE=OFF` |
| Both | `PENTA_BUILD_LEAN=ON`, `PENTA_ML_PROFILE=CPU` or `CUDA` |

The `windows-full-toolboxes` and `linux-full-toolboxes` presets enable
Lean and the CPU ML profile. Pass the matching private SDK options from
[the ML guide](ml-tensors.md) when configuring either preset. The ordinary
release and focused first-paper profiles leave Lean disabled by default.

```powershell
cmake --preset windows-release -B build/windows-lean-only -DPENTA_BUILD_LEAN=ON -DPENTA_ML_PROFILE=OFF
cmake --build build/windows-lean-only --target penta_lean_toolbox
cmake --build build/windows-lean-only --target penta-run pentarnion-studio
ctest --test-dir build/windows-lean-only -R '^lean_bundle_offline_smoke$' --output-on-failure
cmake --install build/windows-lean-only --prefix "C:/test/Isolated release" --component lean_toolbox
```

The normal default build and the command-line and desktop targets depend
on the Lean staging target when enabled. The component command above
installs just the Lean payload for a separate relocation test. Omit
`--component` when producing a complete CMake install image.

## Pins and local inputs

`third-party/lean.lock.json` records the official Windows x86-64 and Linux
x86-64 release archives, lengths, SHA-256 hashes, and executable hashes.
Both archives use Lean **4.33.1**, commit
`819816b2e0a3bf405af45ae5c7af2491d8f5bee6`. Mathlib uses commit
`0df444a360eaa60ab8c11dca51a86af692955474` with the upstream
`lake-manifest.json` pinned by SHA-256. The compiled Studio support
module records its source hash and support version in the staging manifest.

For an online build the staging target downloads the pinned official
Lean archive, checks its length and SHA-256, checks out the locked Mathlib
revision, and uses Mathlib's upstream build cache for the required imports.
Only the build-time acquisition needs network access. Keep these files
outside the source repository with `PENTA_LEAN_DOWNLOAD_CACHE`.

An offline build can pass an absolute path in `PENTA_LEAN_ARCHIVE` or
`PENTA_LEAN_TOOLCHAIN_ROOT`, plus an absolute pinned Git checkout in
`PENTA_LEAN_MATHLIB_ROOT`. The latter must contain the compiled imports,
all transitive package checkouts at their declared revisions, and the
unchanged manifest. To prepare the local checkout:

```powershell
git -c core.autocrlf=false -c core.longpaths=true clone --depth 1 --branch v4.33.1 https://github.com/leanprover-community/mathlib4.git C:/local/mathlib
$env:PATH = "C:/local/lean-4.33.1-windows/bin;" + $env:PATH
Push-Location C:/local/mathlib
lake exe cache get --cache-from=master Mathlib.LinearAlgebra.Multilinear.Basis Mathlib.LinearAlgebra.StdBasis Mathlib.NumberTheory.Real.Irrational Mathlib.Data.Rat.BigOperators Mathlib.Tactic.NormNum Mathlib.Tactic.Ring Mathlib.Tactic.Linarith Mathlib.Tactic.FinCases
Pop-Location
cmake --preset windows-release -B build/windows-lean-local -DPENTA_BUILD_LEAN=ON "-DPENTA_LEAN_TOOLCHAIN_ROOT=C:/local/lean-4.33.1-windows" "-DPENTA_LEAN_MATHLIB_ROOT=C:/local/mathlib"
cmake --build build/windows-lean-local --target penta_lean_toolbox
```

Installed notices and the transitive lock are in `bin/tools/lean/notices`.
The staging manifest `penta-lean.json` records the package pins, byte
count and SHA-256 of every staged file. The verifier runs a real proof
from a clean child module path and checks that Lean reports the staged
prefix. With a relocated payload, rerun it from a writable folder:

```powershell
$bundle = "C:/test/Isolated release/bin/tools/lean"
$env:PATH = "$bundle/bin;$env:SystemRoot/System32"
$env:LEAN_PATH = "$bundle/proof/lib/lean"
$env:LEAN_SYSROOT = $null
$env:LEAN_SRC_PATH = $null
& "$bundle/bin/lean.exe" --version
& "$bundle/bin/lean.exe" --print-prefix
& "$bundle/bin/lean.exe" "$bundle/proof/source/BundleSmoke.lean"
```

Use an equivalent directory and executable without the `.exe` suffix
on Linux.

## Windows x64 packaging checks

The verified Windows upstream archive measured 583,557,483 bytes. The
actual staged proof bundle held 25,982 component files totaling
3,794,830,123 bytes, or 3,798,081,067 bytes with the manifest. The
staged compiler reported the expected revision and private sysroot.
The `lean_toolbox` install component ran the real Mathlib and Studio
import proof from a read-only relocation with spaces and a non-ASCII
directory name. Six exact proof audits and ten rejection fixtures also
passed against this payload.

The official Linux archive SHA-256 and executable SHA-256 were verified
from the download. Executable and install verification in this run used
Windows x64.

