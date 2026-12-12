Trainable Studio functions

Run affine-regression.p for a variable-batch affine fit, held-out loss and CPU
reload. Run nonlinear-custom-loss.p for composed .p model helpers, manual Adam
steps with explicit state, a custom loss and a model round trip.

Both scripts choose an available device automatically and create model snapshots
beside the script. Run from a writable copy if the example directory is read-only.
See docs/ml-training.md for the supported callback subset and checkpoint semantics.