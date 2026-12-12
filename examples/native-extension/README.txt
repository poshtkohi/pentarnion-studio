Pentarnion dynamics via a native extension

The library supplies four checked functions for the bracketing family
A*p + (1-eta)*B*(p*p) + eta*(B*p)*p with explicit order at gamma = 0.6.

  fields.rhs(p,A,B,eta)         Pentarnion vector field
  fields.jacobian(p,A,B,eta)    Real 5-by-5 coordinate Jacobian
  fields.batch(states,A,B,eta)  Fields at each state in a Pentarnion matrix
  fields.value_and_jacobian(p,A,B,eta)  Record with both field and Jacobian

Open project.pprj in Studio and select ordered_fields.cpp. Edit the C++ source
and ordered_fields.hpp in the editor. Press F7 to check the active C++ buffer
with GCC. Press F5 from a C++ tab to save changed C++ sources and headers and
build the module declared in ordered-fields.pnx.json. GCC diagnostics appear
in Problems with source locations. After a successful build, select
ordered-fields.p and press F5 to run the verification.

For a standalone C++20 compiler and CMake build, run these commands from the
example source directory.

  cmake -S . -B build-extension -DCMAKE_BUILD_TYPE=Release
  cmake --build build-extension --config Release

For the standalone build, open build-extension/package/project.pprj in Studio
and run ordered-fields.p.
It compares the native RHS and batch with direct Pentarnion expressions and
checks the Jacobian using a centered directional derivative. It also compares
eta=0 and eta=1 to show that the two bracketings give different fields.

The Studio source build target is penta_ordered_fields_extension. That target
places the compiled DLL or SO beside the manifest in examples/native-extension.
See sdk/native-extensions/README.md for the manifest, ABI, and SDK locator.
