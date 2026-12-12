# Trainable Studio functions

Write the forward pass as an ordinary typed Studio function that returns an
`mltensor`. Bind each formal argument by name with `mlinput_like`,
`mlparameter`, or `mlconstant`. The binding contains enough information to check
the input rank, dtype, and non-batch extents. The same model can accept different
sample counts when its first input extent is marked variable.

```p
function mltensor forward(mltensor x,mltensor w,mltensor bias) {
    return mladd(mlmatmul(x,w),bias);
}
string device=mldevices().auto_device;
mltensor data=mltensor([-1.0;0;1.0],options(device=device,dtype="float64"));
mltensor target=mltensor([-2.5;-.5;1.5],options(device=device,dtype="float64"));
mltensor weights=mltensor([0.0],options(device=device,dtype="float64"));
mltensor offset=mltensor(0.0,options(device=device,dtype="float64"));
mlmodel model=mlbuild(@forward,options(x=mlinput_like(data,options(variable_batch=1)),
    w=mlparameter(weights),bias=mlparameter(offset)));
record result=mlfit(model,options(x=data),target,options(epochs=10,batch_size=2,
    seed=7,shuffle=1,optimizer="adam",learning_rate=.1,loss="mse"));
mltensor predicted=mlpredict(result.model,options(x=data));
```

The [affine example](../examples/machine-learning/ml-training/affine-regression.p) trains on
seven seeded samples with batch size three and checks error against a held-out
set. The [nonlinear example](../examples/machine-learning/ml-training/nonlinear-custom-loss.p)
uses a smooth activation, a frozen constant, manual Adam steps, a custom loss,
and a reload check. Open [the example project](../examples/machine-learning/ml-training/project.pprj)
or run the two scripts from a writable copy. Model files are relative to the
script's data directory.

## Model and callback contract

| Call | Purpose |
|---|---|
| `mlinput_like(t[, options(variable_batch=1)])` | Bind input rank, dtype and extents. The leading axis is the sample axis for variable-size batches. |
| `mlparameter(t)`, `mlconstant(t)` | Bind an initial named weight or a frozen tensor. Reusing a formal in the forward pass shares one weight. |
| `mlbuild(@forward, bindings[, options(device=...)])` | Validate named bindings and the supported forward architecture, yielding an immutable model snapshot. |
| `mlparams(model)` | Inspect the named trainable tensors. |
| `mlpredict(model, inputs[, options(training=...)])` | Evaluate with named inputs. Evaluation mode is the normal inference choice. |
| `mlfit(model, inputs, targets[, options(...)])` | Run mini-batch training and return a report with a new model. |

Stay with real float32 and float64 tensors, ordinary typed helper calls, the
supported ML arithmetic, reshape and reductions, and `mltanh` and `mlrelu`.
`mlmatmul` plus a broadcast bias implements an affine layer. Use the same device
for all operands of a tensor operation. A custom callback should use pure ML
operations and return its tensor. Explicit host reads, mutation of model state,
and unsupported operations are diagnosed. Keep loops or general data-dependent
control flow outside callbacks. Mode checks, where used, belong in the checked
control-flow subset.

Initial weights are values supplied at model creation. For random
initialization, seed Studio's generator with `rng(seed)` and construct the
parameter tensor once from `rand` or `randn` before `mlbuild`. The fitting
`seed` controls the training sampler independently.

## Explicit differentiation and optimizer steps

A manual objective has typed tensor formals. `mlvaluegrad` matches those formals
by name to the parameter record and the batch record. Every argument goes in
exactly one record. Return one rank-zero real floating-point ML tensor. The
report contains `loss`, named `gradients`, named integer `used` flags, and
`unused`. A connected weight can have a zero-valued gradient tensor. An unused
weight has a zero flag and no gradient entry. Every request computes fresh
gradients without implicit accumulation.

```p
function mltensor objective(mltensor w) {
    mltensor twice=mladd(w,w);
    return mlmul(twice,twice);
}
mltensor w=mltensor(3.0,options(device="cpu",dtype="float64"));
record weights=options(w=w);
record vg=mlvaluegrad(@objective,weights,options());
record next=mlstep(weights,vg.gradients,options(optimizer="sgd",learning_rate=.1));
display(mlhost(vg.loss,"scalar"),mlhost(vg.gradients.w,"scalar"),
    mlhost(next.params.w,"scalar"));
```

The printed values are 36, 24, and approximately 0.6. `mlstep` supports
`"sgd"` and `"adam"`. It returns new `params` and `state`. Supply the previous
state in `options(state=...)` on the next Adam step. Continue from the new
parameter record explicitly. Training versus evaluation mode is distinct from
whether gradients are requested.

A fitting loss, by contrast, receives exactly two tensors in order
`(prediction,target)`. Use `loss=@your_loss` to select an ordinary typed
callback and return one scalar. The built-in options are `loss="mse"` and
`loss="bce_logits"` and `loss="coordinate_mse"`. Binary cross-entropy consumes logits directly. Coordinate MSE averages squared differences across all algebra samples and basis coordinates. Built-in losses
require identical shapes including the sample axis and the same dtype.
A `[B,1]` prediction paired with a `[B]` target is an error. The training
report gives `model`, `steps`, `epochs`, `final_loss`, `validation_loss`,
`training_metrics`, `validation_metrics` and a `checkpoint` reference.
Supply both `validation_inputs` and `validation_targets` to evaluate on a
separate dataset.

## Background jobs and replay

Use `background` with a typed .p function that calls `mlfit`. Inspect its
handle with `taskinfo`, obtain a completed fit with `await`, and request
cancellation with `cancel`. Each fit owns its optimizer and sampler and
publishes a new snapshot. The starting snapshot remains reusable by other
jobs. On cancellation, use the last completed checkpoint. A partly evaluated
batch has no committed parameter update. The job history can refer to its
checkpoint and small metrics. Use the explicit model format for weights.

Use `mlsave(model,path[, options(...)])` to save a snapshot. To reload, supply
the same checked forward function to `mlload(@forward,path[, options(device=...)])`.
The format checks the stored schema and architecture fingerprint. Matching
weights and compatible optimizer state can be remapped between CPU and CUDA.
A fitting checkpoint includes optimizer state, epoch, step and the sampler
position. Pass `checkpoint="fit.checkpoint.json"` to save completed updates.
`max_steps` caps additional steps, so a test can pause partway through an epoch
and continue toward the same total `epochs` after reload. Keep the same input
values, training configuration, order and build for deterministic CPU replay.
A CPU/CUDA comparison uses numerical tolerance appropriate to the dtype.
The saved format allows up to 24 MiB of raw tensors. For replay validation,
fitting fingerprints the inputs and targets from their host bytes. Model
operations, gathered batches, gradients and optimizer updates stay resident.
Preflight and final metrics evaluate the complete dataset within the resident
tensor limits. For typed access to weight names immediately after reload, use
options(schema=initial_model,device=...). The first formal that binds a shared
parameter defines its public name.

## Verification commands

Follow [ML profile setup](ml-tensors.md) to configure the SDK and runtime for
each build. On Windows, run the following with the UCRT64 build-tool paths on
`PATH`, setting `$Build` to an already configured build directory.

```powershell
cmake --build $Build --target penta-run penta_ml_tensor_language_tests penta_ml_training_language_tests --parallel 3
ctest --test-dir $Build -R 'ml_tensor_|ml_training_' --output-on-failure
```

Select `PENTA_ML_STRICT_CUDA=ON` in a CUDA hardware test build, or explicitly run
`penta_ml_training_language_tests cuda <build>/bin/modules`. That mode requires
an available CUDA device and tests resident forward, derivative, and update
operations. The ordinary optional CUDA test reports a skip when the device is
absent. The core build checks that user source can be analysed without
installing the ML provider.

Task 3 can use typed forward functions, named input and weight identity,
explicit differentiation and step APIs, and versioned training snapshots.
See the [differentiable algebra guide](ml-differentiable-algebra.md) for ordered products and their gradients.

## Observed Windows results

- The CPU-only provider passed direct LibTorch and Studio language tests.
  The CPU language fixture passed 19 checks, including exact same-build Adam
  continuation and cancellation through Studio's background job controls.
- The CUDA profile passed 9 strict training language checks on the NVIDIA
  RTX PRO 4000 Blackwell, including a CPU-to-CUDA continuation and a saved
  CUDA-to-CPU remap. Hidden CUDA failed the strict test. The CPU-only
  optional CUDA check reported skip code 77.
- The seven-sample affine example ran 165 steps with batch size 3. Its training
  MSE fell from 2.28788332246367 to 5.51565896745896e-20. Its held-out
  MSE was 4.32505375082636e-21.
- The nonlinear custom-loss example lowered loss from 0.294560538200299
  to 0.210512809424177 with one explicit step, then to 6.4574919361627e-6
  with fitting.
- The shared float64 derivative was 24 at w=3 and the loss was 36. SGD at
  learning rate 0.1 produced w=0.6. Repeating the gradient query preserved 24.
- The same-build CPU continuation fixture compared final predictions at
  MSE below 1e-24. Strict cross-device checks used documented fixture
  tolerances. Linux validation remains open.
