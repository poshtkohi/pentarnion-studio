# Editor assistance and native modules

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

Run `main.p` to inspect the native module catalogue and a simple typed calculation. Use Check, then Ctrl+Space for completion, hover for signatures/types, Ctrl+Shift+I for the docked Symbol Inspector and F12 for a declaration. Help &gt; About Pentarnion Studio contains Feature Rules for reference hashes and Native Modules for module status. It remains open beside the source. It does not execute documentation.

To inspect a call frame, enter these two commands in the same Command Window:

```text
function real failing(real x){return sqrt(-x);};
failing(2)
```

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
