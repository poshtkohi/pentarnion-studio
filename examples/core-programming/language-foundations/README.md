# Reusable scientific language

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

Relative imports resolve beside `main.p`; penta-run `main.p` also runs this example.

Expected deterministic lines (the final timing varies):

```text
bounds: 8 12
scaled: 13
changed gain: 4
captured callback: 10
module callback: 9
complex unit: complex(0, 1)
complex square: complex(-1, 0)
Pentarnion: 1 + i + j
native cube: 27
execution seconds (compilation excluded): <nonnegative seconds>
```

## Supporting files

- [`helpers.p`](helpers.p) · Supporting script

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
