# Trainable Studio functions

Train models written in Pentarnion Studio and check that saved parameters give consistent predictions after reloading. The project moves from an affine fit to a nonlinear model with a custom loss and explicit optimiser state.

## Run in Studio

With the optional machine-learning backend available, open [project.pprj](project.pprj), open a script, and choose **Run File**.

| Script | What to inspect | Saved model |
| --- | --- | --- |
| [Affine regression](affine-regression.p) | Variable batch size, training and held-out error, and agreement with the model reloaded on the CPU. | `affine-regression.model.json` |
| [Nonlinear custom loss](nonlinear-custom-loss.p) | Composed model helpers, explicit Adam state, the first gradient for a shared parameter, and a model round trip. | `nonlinear-custom-loss.model.json` |

Both scripts select an available device automatically and report the training device. Run from a writable copy if the example directory is read-only. See the [ML training guide](../../../docs/ml-training.md) for supported model callbacks and checkpoint semantics.

[Machine Learning examples](../README.md)
