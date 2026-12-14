# Standalone Windows packaging sources

The main Studio build does **not** require the optional compiled distribution
SDK, Cython or MATLAB. Use `docs/BUILDING.md` for an ordinary source build.

This directory preserves the complete editable implementation of the standalone
preview's launchers, installer lifecycle, payload staging, native bridge and
compiled Python/MATLAB export adapters. No first-party algorithm is supplied only
as an opaque binary. The original inline native and export runtimes also remain
readable in `src/ode`, `src/native_functions` and `src/export`.

`PENTA_DISTRIBUTION_BUILD=OFF` is the normal default. The optional `ON` path uses
the same numerical implementations through a compiled SDK and app-local paths.
It is a Windows packaging mode, not a prerequisite for native model compilation.

## Rebuild the optional SDK

Requirements: Python 3.11+ for orchestration; pinned GCC 16.2 UCRT64 and the full
project dependency SDKs. Optional Python adapter compilation uses the CPython
3.12.14 developer installation (headers and `python3.lib`) and Cython 3.1.8.
The MATLAB adapter uses an external, separately licensed MATLAB R2020a developer
SDK. MATLAB and its headers/import libraries are not redistributed.

Use a regular developer Python installation for packaging. On a user's machine,
Python exports run with an external Python installation. Windows exports that
include the compiled companion use 64-bit CPython 3.10 or later and the packages
listed in the generated `requirements.txt`.

Download the Cython wheel from the official PyPI Cython 3.1.8 release and verify
it against `components/export-python/cython-wheel.json`. No wheel is committed.
Choose a new output directory **outside** the checkout:

```powershell
python packaging/build-components.py prepare --out C:/penta-build/components
python packaging/build-components.py bridge --out C:/penta-build/components --compiler C:/msys64/ucrt64/bin/g++.exe
python packaging/build-components.py python --out C:/penta-build/components --compiler C:/msys64/ucrt64/bin/g++.exe --python-dev C:/Python312/python.exe --cython-wheel C:/downloads/cython-3.1.8-cp312-cp312-win_amd64.whl
python packaging/build-components.py matlab --out C:/penta-build/components --compiler C:/msys64/ucrt64/bin/g++.exe --matlab-sdk "C:/Program Files/MATLAB/R2020a"
cmake --build C:/penta-build/studio --target penta_native_controls
python packaging/build-components.py sdk --out C:/penta-build/components --native-controls-build C:/penta-build/studio
```

The bridge command builds and runs fresh numerical parity executables, one
compiler process at a time. The other commands compile adapters without starting
MATLAB or a desktop graphics session. For a complete distribution SDK both
optional export components are currently required; an ordinary Studio build
needs neither. New component builds require their own acceptance validation.

Configure `C:/penta-build/studio` with `-DPENTA_DISTRIBUTION_BUILD=ON` and the
normal Windows dependency settings before building the controls target. Build
the remaining application targets in the same directory. The launcher's
app-local runtime uses the generated SDK, whose manifest records the bridge,
controls, and export component hashes.

## Build the installer

The stable scientific Windows package can use `repackage_public.py` to retain
the validated host, scientific modules, SDK, and toolchain bytes. The recipe
rebuilds the installer with public licence notices, the hash-verified 1.0 Word
and PDF manuals, offline HTML and Markdown, the reviewed source, and examples.
It validates the base installer hash and audit
against its release identity and checks the two installed acceptance receipts
from the same fixture.

Use a **clean extraction of the exact release source ZIP** for `--source`; the
script checks both file inventory and byte identities against that ZIP. Choose
a new output directory outside both the source and validated base directories.
Use short Windows staging paths so third-party developer SDK filenames remain
within filesystem/tool limits; no global long-path policy change is needed:

```powershell
python packaging/repackage_public.py --base-release C:/validated-release --lifecycle-receipt C:/validation/installer-lifecycle.json --workflows-receipt C:/validation/installed-acceptance.json --source C:/extracted-release-source --source-archive C:/downloads/Pentarnion-Studio-Source.zip --source-revision COMMIT_SHA --out C:/new-public-release --inno C:/tools/innosetup/ISCC.exe
```

To refresh Studio and its command-line tools while retaining the baseline
scientific DLLs and SDK, build `pentarnion-studio`, `penta-run`, `penta-check`
and `penta-export` from the reviewed source with `PENTA_DISTRIBUTION_BUILD=ON`.
Add `--rebuilt-bin C:/penta-build/studio/bin` when repackaging. The packager
applies the Windows UTF-8 and long-path manifests to the four rebuilt executables
and records their hashes. Check the new installer's import audit and rerun
installed tests on the resulting artifact. Use the full build procedure below
for changes to the scientific DLLs or SDK.

To obtain the baseline payload, install the checksum-verified release in an
isolated installer test directory and pass the installed application directory
with `--base-payload`. The packager verifies the required files against the
validated baseline inventory before copying them.

`build_public_manuals.py` creates the local HTML/Markdown guides from the public
authoring text. All styling and formula text are offline. The package retains
matching third-party corresponding sources and relink materials. Installer
acceptance applies to its specific installer hash. Current exports carry their
runtime licence notices. For an older export, see `docs/REDISTRIBUTION.md`.

For a **fresh host/SDK rebuild**, use the ordinary source and component builders
above, then the original lower-level staging path described below. That path
expects separately generated, public-reviewed DOCX/PDF editions named
`Pentarnion-Studio-Quick-Start` and `Pentarnion Studio Programming Fundamentals`.

`build_release.py --help` lists every explicit input. Prepare a new source archive
using `tools/source-archive.py`, the built application `bin`, deployed vendor DLLs,
the generated runtime SDK, the full pinned MSYS2 development prefix with its
package metadata, and the reviewed documentation. The SDK retains the compiled
Python export companion. Users supply the Python interpreter and scientific
packages when running exported Python programs.
Use Inno Setup 7.1.1 and a new output directory. The builder downloads nothing.
Large dependency corresponding-source/relink companions are separate inputs and
GitHub Release assets. Do not commit their archives or installed SDKs to Git.

The packaging implementation preserves the preview's conservative payload and
relink role checks. A public release must update its licence text and use the
newly confirmed first-party licence. The builder refuses an unlicensed source
root. See `docs/PUBLIC_RELEASE.md` and `docs/REDISTRIBUTION.md` before release.
The old research-preview executable is not silently relicensed by publishing
these sources.

`vendor/libtiff-no-jbig` records the exact no-JBIG rebuild configuration/patch.
Get the hash-pinned upstream tarball separately. Excluding JBIG means the old
development runtime DLL directory must not be copied blindly into a public
installer. All codec/source/notice obligations for the actual closure remain.

Source recipes are reproducible procedures with explicit versions and hashes;
byte-identical output across different machines/toolchains is not claimed.
Do not run desktop graphics stress tests as part of packaging validation.
