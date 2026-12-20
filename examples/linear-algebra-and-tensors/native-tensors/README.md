# Native tensor fields and ODEs

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`column_major_fields.p`](column_major_fields.p) | Genuine rank-three fields use column-major entries and full algebra values. |
| [`typed_tensor_decay.p`](typed_tensor_decay.p) | Shape-specialized native tensor ODE, cached across runtime-value changes. |

## Project notes

`column_major_fields.p` demonstrates genuine rank-three storage/indexing, full quaternion entries and distinct ordered left/right actions.

`typed_tensor_decay.p` compiles an eight-coordinate tensor ODE, measures its execution with compilation excluded, compares the analytic decay, and plots two complete state coordinates. Repeat it to reuse the unchanged native body.

See `specs/typed_tensors_v0_2.txt` for declared native/runtime shape limits.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
