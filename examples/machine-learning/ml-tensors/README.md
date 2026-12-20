# Optional ML tensor devices

Create tensors and work with a machine-learning device with `mltensor`.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open [`tensor-devices.p`](tensor-devices.p) and choose **Run File** (F5).

## Project notes

Open `project.pprj` and run `tensor-devices.p` with a CPU or CUDA ML profile. The script starts with "auto". Set requested\_device to "cpu" or "cuda:0" to require a particular backend. mlinfo reports where the product resides. The script checks a small matrix product, demonstrates trailing bias broadcasting and recovers a quaternion tensor with its basis intact.

See `docs/ml-tensors.md` for installation, device diagnostics and tests.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
