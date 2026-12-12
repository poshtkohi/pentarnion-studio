# Machine Learning

Train models in Studio, inspect the device used for tensor operations, and use differentiable algebra to fit an ordered Pentarnion model. These examples use the optional machine-learning backend.

## Start here

| Project | What to try |
| --- | --- |
| [Tensor devices](ml-tensors/) | Run `tensor-devices.p` to multiply tensors and inspect the selected device with `mlinfo`. |
| [Trainable Studio functions](ml-training/) | Start with `affine-regression.p` to fit an affine model and evaluate held-out loss. Then try `nonlinear-custom-loss.p` for a custom loss and explicit Adam steps. |
| [Differentiable algebra](ml-differentiable-algebra/) | Run `bracket-field-fit.p` to fit the bracketing coefficient of a Pentarnion field to targets generated with native multiplication. |
| [Ordered expression tree ranking](ml-expression-tree-ranker/) | Run `ordered-identity-ranker.p` to train a ranker on ordered expressions. The quaternion control gives a second algebra to compare. |

Open the project's `.pprj` in Studio and run the chosen script. See the [ML backend and device guide](../../docs/ml-tensors.md) for CPU and CUDA setup. Use a writable copy for examples that save model snapshots.

[All example categories](../README.md)
