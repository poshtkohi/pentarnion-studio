# Exception handling

Catch an application error and keep other diagnostics visible.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`exceptions.p`](exceptions.p) and choose **Run File** (F5).

## Project notes

It throws an error for an invalid frequency, checks its code in the inner handler, and rethrows the original diagnostic to the enclosing handler. The enclosing handler reports the recovery in the Command Window. The script then checks a valid period.

See Exception handling under Core Programming in Help.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
