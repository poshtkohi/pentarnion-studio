# Serialization

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`records-and-arrays.p`](records-and-arrays.p) | Preserve the integer exactly, along with the matrix shape and algebra value. |
| [`class-checkpoint.p`](class-checkpoint.p) | A checkpoint stores typed data and restores it using the class already in scope. |

## Project notes

```text
records-and-arrays.p round-trips a typed record, an exact 64-bit integer,
a matrix, and a Pentarnion through JSON text and an in-memory binary buffer.
```

`class-checkpoint.p` saves a derived value class in both formats. It restores the same derived state and calls its virtual method through a base view. The example writes its checkpoints under results/serialization.

See Serialization under Core Programming in Help for supported values, prototypes, and the file format.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
