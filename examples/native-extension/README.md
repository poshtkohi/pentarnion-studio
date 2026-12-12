# Studio Native Extensions

Build a C++20 extension in Studio and call it from a `.p` script. The example evaluates an ordered Pentarnion vector field, its analytic Jacobian, and the field at a batch of states. The brackets in the quadratic term are part of the model.

```math
F_\eta(p)=Ap+(1-\eta)B(pp)+\eta(Bp)p.
```

## Build and run in Studio

1. Open [project.pprj](project.pprj) with a GCC toolchain available. The [extension manifest](ordered-fields.pnx.json) declares the module. The [source](ordered_fields.cpp) and [header](ordered_fields.hpp) implement it.
2. Select `ordered_fields.cpp`. Press **F7** to check it or **F5** to build the module. GCC diagnostics appear in **Problems**, with links to their source locations.
3. Run [ordered-fields.p](ordered-fields.p). It compares the extension against direct Pentarnion expressions, checks the Jacobian with a centred directional difference, and verifies that the two bracketings give different fields.

| Export | Returns |
| --- | --- |
| `fields.rhs` | The vector field at one state |
| `fields.jacobian` | The real coordinate Jacobian |
| `fields.batch` | The vector field at each state in a Pentarnion matrix |
| `fields.value_and_jacobian` | A record containing both the field and its Jacobian |

## Build from a terminal

Run these commands from this directory with CMake and a C++20 compiler.

```sh
cmake -S . -B build-extension -DCMAKE_BUILD_TYPE=Release
cmake --build build-extension --config Release
```

Open `build-extension/package/project.pprj` in Studio and run `ordered-fields.p`. The [Native Extensions SDK guide](../../sdk/native-extensions/README.md) explains the manifest, ABI, and SDK location.

[All example categories](../README.md)
