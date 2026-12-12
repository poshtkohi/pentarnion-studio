# Studio Native Extensions SDK

The Windows and Linux SDK exposes a versioned C ABI for trusted native libraries called from Pentarnion Studio. `include/penta_native_extension.h` is the C interface. `include/penta_native_extension.hpp` provides checked C++20 spans and an exception-to-diagnostic adapter. Extension authors can use the C header without linking a Studio or Qt library.

The [ordered fields example](../../examples/native-extension/) builds a module with a Pentarnion right-hand side, its analytic Jacobian, and a batched evaluator. It works with a C++20 compiler and CMake on Windows or Linux.

## Build from Studio

Open the example's `project.pprj` and select `ordered_fields.cpp`. Studio lists the C++ source, its header, and the `.p` caller together. Put C++ translation units and editable headers in the project manifest's `sources` array. Keep one `.pnx.json` manifest at the project root. Its platform library name determines the build output.

- **F7 in a C++ source or header** checks the active editor buffer with GCC. The project and SDK include directories resolve the source's headers.
- **F5 in a C++ source or header** saves changed C++ files and compiles the listed `.cpp`, `.cc`, or `.cxx` units into the manifest's library. Select a diagnostic in Problems to open its file and location.
- **F5 in the `.p` caller** runs the checked Pentarnion script and calls the compiled library through the extension worker.

## Standalone build

From the example directory, configure and build with the platform compiler on `PATH`.

```sh
cmake -S . -B build-extension -DCMAKE_BUILD_TYPE=Release
cmake --build build-extension --config Release
```

The resulting `build-extension/package` directory contains `project.pprj`, `ordered-fields.p`, `ordered-fields.pnx.json`, the sources, and the platform library. Open the package project in Studio and run `ordered-fields.p`. If the example was copied away from the source checkout, pass `-DPENTA_NATIVE_EXTENSION_SDK=<path-to-sdk/native-extensions>` when configuring it. Windows builds can use a C++20 MinGW-w64 compiler from a UCRT64 shell or a C++20 Visual Studio developer shell. Linux builds can use GCC or Clang. When using a standalone Ninja build with MinGW-w64, put its `bin` directory and `ninja` on `PATH` before configuring.

## Package manifest

The UTF-8 `.pnx.json` file declares the package ID, release, platform library filenames, algebra ID, supported range of gamma, and a list of named entry points. Each entry point declares `parameters` and `returns`. Each port has a `name`, a `type`, and an optional fixed `shape` for matrices. Supported types are `real`, `matrix`, `pentarnion`, and `pentarnionmatrix`. The optional `summary` and `role` fields document an entry point. Studio checks that an `ode_rhs` export returns a value matching the state type and shape and that an `ode_jacobian` export returns a fixed square real matrix matching the state dimension. Call these exports explicitly from Studio source.

```p
import extension "./ordered-fields.pnx.json" as fields;
pentarnion v = fields.rhs(p, A, B, eta);
record package = fields.info();
```

One declared output is returned directly. Multiple outputs are fields in a Studio record. `Check` validates calls from the manifest without executing extension code. On explicit Run, the binary loads in a separate worker process for the call. `fields.info()` reports package identity and binary and manifest hashes without loading the library. For a package pinned to a particular build, put the lowercase SHA-256 for each deployed platform library in the manifest's optional `sha256` object. Keep the manifest and library together to preserve relative resolution. Research archives capture extension provenance. Reproducing a run with native extensions requires the original source and the matching native packages outside the archive.

## ABI and value ownership

Export the C entry point `penta_native_extension_query_v1`. Return an immutable descriptor with `struct_size`, `abi_version`, the manifest's package ID and release, and the callable export table. Bind each entry point to an `int32_t` function that accepts `PentaNativeCall*`. A return code of zero marks success. Nonzero codes can include a UTF-8 message in the supplied diagnostic buffer. Treat input pointers, result buffers and diagnostic storage as borrowed for the duration of the call. Write results into the supplied buffer within `capacity`, then publish output `rows`, `columns` and `count`. Keep the output type and buffer pointer supplied by the host. The C++ adapter catches exceptions locally and returns a diagnostic.

Matrix entries are column-major. Each Pentarnion entry contains five consecutive `double` coefficients in the order `1, i, j, k, ell`. The call provides gamma for `A_gamma_v1`. The extension is responsible for preserving multiplication order and result semantics. Give arrays their actual row and column counts. Validate dimensions before calculating sizes or writing coefficients. The SDK span helpers perform those checks for standard layouts.

Keep each entry point serial. The SDK supplies typed values and status diagnostics. Plotting, script execution, workspace mutation, and the Parallel Computing Toolbox belong to the Studio program that calls the extension. The worker gives crash isolation and a deadline. File and network access follow the operating system's permissions, so run extension libraries from sources you trust. Package deployment and builds are explicit local actions.
