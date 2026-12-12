# Differentiable algebra models

Open [the example project](../examples/machine-learning/ml-differentiable-algebra/project.pprj)
to fit a bracket-sensitive Pentarnion model and compare it with quaternion
and octonion controls. Enable either the CPU or CUDA profile of the optional
Machine Learning Toolbox. The examples use only Studio .p source.

## Ordered products and coordinates

| Call | Meaning |
|---|---|
| `mlalgmul(x,y)` | Multiplies each pair of algebra elements in the written order using the registered structure constants. Operands must match in algebra, basis, family parameter, dtype and device. Sample axes broadcast separately from coordinates. |
| `mlcoords(x)` | Represents the resident value as real numbers with the basis coordinate along the last axis. For a batch of `B` five-dimensional Pentarnions the logical shape is `[B,5]`. The operation stays differentiable on the device. |
| `mlwrap(coords,witness)` | Uses the algebra metadata of an existing algebra-valued ML tensor to wrap floating coordinates. The last extent must equal its basis width. The preceding extents determine the result's logical shape. |
| `mlscale(theta,x)` | Multiplies every coordinate of `x` by a rank-zero real floating tensor `theta` on the same device and dtype. With a resident `theta` the gradient can flow through the scale. |
| `x+y`, `x-y`, `mladd(x,y)`, `mlsub(x,y)` | Adds or subtracts compatible resident algebra tensors. |
| `coordinate_mse(pred,target)` | A rank-zero real tensor equal to the mean of the squared differences across all sample entries and basis coordinates. Pass `loss="coordinate_mse"` to `mlfit`. |
| `mlhost(t)` | Explicitly reads a numerical value back into Studio. Use `mlhost(mlcoords(t),"matrix")` when the released coordinate representation has rank two. |

For a basis \\(e_i\\), `mlalgmul(x,y)` returns
\\(z_k=\\sum_{i,j} x_i y_j C_{ijk}\\), where \\(e_i e_j=\\sum_k C_{ijk}e_k\\).
Each nested call defines its own multiplication. Write
`mlalgmul(mlalgmul(a,x),x)` and `mlalgmul(a,mlalgmul(x,x))` separately when
bracketing matters. `mlmul` multiplies coefficients componentwise.

An imported rational table and the Pentarnion family use their existing
Studio metadata. A Pentarnion at `gamma=0` still has five coordinates. Equal
basis widths alone give no assurance of compatibility. The stored algebra
identity and family parameter travel with bindings and checkpoint values.

Training supports float32 and float64. Algebra metadata inspection through
`mlinfo` reports `coefficient_evidence="floating_approximation"` for the
algebra payload. A real coordinate result is `floating_coordinates`. Exact
source coefficients are rounded at the device precision, and a successful
numerical comparison does not prove an algebraic identity.
`coordinate_mse` uses the chosen coordinates with equal weight. It does
not use an algebra norm, conjugation or an invariant metric.

A rank-eight algebra tensor can expose nine resident coordinate axes. Before
recovering it as a Studio host tensor, reshape or reduce it on the device to
at most eight axes.

## Worked study

```p
function mltensor bracket_field(mltensor x,mltensor a,mltensor theta) {
    mltensor left=mlalgmul(mlalgmul(a,x),x);
    mltensor right=mlalgmul(a,mlalgmul(x,x));
    return right+mlscale(theta,left-right);
}
```

[Fit the bracket coefficient](../examples/machine-learning/ml-differentiable-algebra/bracket-field-fit.p)
generates training and held-out targets using Studio's native ordered
multiplication and a coefficient of 0.35. The model binds `x` as a variable
batch input, `a` as a frozen tensor and `theta` as a trainable scalar.
It saves the fitted model, reloads it with the checked function, and
compares held-out predictions and the gradient before and after reload.

At `gamma=1`, `a=i` and `x=j`, the two products are \\((k-\\ell)/2\\) and
\\(-i\\). The coefficient derivative in basis order \\((1,i,j,k,\\ell)\\) is
\\((0,1,0,1/2,-1/2)\\). Selecting the \\(i\\)-coordinate gives a scalar loss
with derivative 1.

[Check right alternativity](../examples/machine-learning/ml-differentiable-algebra/right-alternative-controls.p)
uses three nontrivial input elements per algebra. In the quaternion
and octonion controls, the repeated right argument makes the two
products equal. The bracketing parameter participates in evaluation
and its numerical derivative is zero.

## Build and verify

Use a separate build directory per profile. The Studio build reads the
LibTorch SDK and original license paths supplied at configure time. The
[ML tensor guide](ml-tensors.md#build-and-verify-release-profiles) gives the
toolchain setup and pinned LibTorch versions.

```powershell
cmake --preset windows-release -B build/windows-ml-off -DPENTA_ML_PROFILE=OFF
cmake --build build/windows-ml-off --target penta_ml_algebra_language_tests
ctest --test-dir build/windows-ml-off -R '^ml_algebra_core_only$' --output-on-failure

cmake --preset windows-release -B build/windows-ml-cpu -DPENTA_ML_PROFILE=CPU "-DPENTA_LIBTORCH_ROOT=$CpuSdk" "-DPENTA_ML_TORCH_LICENSE=$TorchLicense"
cmake --build build/windows-ml-cpu --target penta_ml_algebra_language_tests penta-run
ctest --test-dir build/windows-ml-cpu -R '^ml_algebra_' --output-on-failure

cmake --preset windows-release -B build/windows-ml-cuda -DPENTA_ML_PROFILE=CUDA -DPENTA_ML_STRICT_CUDA=ON "-DPENTA_LIBTORCH_ROOT=$CudaSdk" "-DPENTA_ML_TORCH_LICENSE=$TorchLicense"
cmake --build build/windows-ml-cuda --target penta_ml_algebra_language_tests penta-run
ctest --test-dir build/windows-ml-cuda -R '^ml_algebra_' --output-on-failure
```

Use `linux-release` with the corresponding pinned Linux x86-64 SDK for the
Linux build. The strict CUDA test requires a real usable device. In the
optional profile the device-dependent test returns CTest skip code 77 if
CUDA is unavailable. Run `ctest -V -R '^ml_algebra_'` from the build
directory to see the coefficient estimate, held-out loss, mandatory
derivative and alternative-algebra gradients reported by the example tests.

The language regression compares every product of basis pairs and
nonsymmetric mixed-coordinate batches against Studio's native algebra
routines. Its reverse-mode reference uses the native left and right
multiplication matrices, their transposes and a nonuniform upstream
coordinate vector. It also checks the sum of sample contributions for a
shared scalar algebra element and independently evaluates centered
finite differences with step \\(10^{-5}\\) in native float64 arithmetic.

| Comparison | float64 | float32 |
|---|---:|---:|
| Forward product and CPU/device Frobenius error | `4e-12` | `2e-5` |
| Reverse derivative and CPU/device Frobenius error | `6e-12` | `6e-5` |
| Independent finite-difference absolute error | `8e-8` | — |

The fitted coefficient acceptance tolerance is `5e-6` and the held-out
coordinate MSE must be below `1e-10`. The demonstration writes
`bracket-field.model.json` alongside its working data. CTest runs in a
separate directory.

## Windows verification

The forward model, gradient and fitting checks were run on Windows x64 with
LibTorch 2.10.0. CUDA ran on an NVIDIA RTX PRO 4000 Blackwell with driver
595.97. The example defaults to CPU. Set study_device to "cuda:0" to require
that device. The float32 checks use the same model and data at that dtype.

| Backend and dtype | Fitted theta | Held-out coordinate MSE | Selected derivative |
|---|---:|---:|---:|
| CPU float64 | 0.35 | 2.0954e-32 | 1 |
| CPU float32 | 0.350000023841858 | 1.7233e-14 | 1 |
| CUDA float64 | 0.35 | 8.3585e-33 | 1 |
| CUDA float32 | 0.350000023841858 | 2.2232e-15 | 1 |

The quaternion and octonion controls returned zero in all four runs. The
provider-level mixed forward and reverse tests observed maximum absolute
errors of 2.74181e-6 in float32 and zero in float64 for those fixtures.
A real checkpoint written before differentiable algebra reloaded correctly.
Linux execution was outside this verification run.

The final Windows build passed 14 focused CTest targets covering the core,
parser, desktop Help, M1 tensors, M2 training, and M3 differentiable algebra.
Direct profile checks also passed with the private CPU provider, with the CUDA
provider in required-device mode, and with the ML provider absent. The algebra
suite ran 33 CPU checks and 25 strict CUDA checks. An offscreen Studio launch
opened the example project successfully.
