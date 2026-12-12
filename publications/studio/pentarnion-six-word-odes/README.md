# Six quadratic pentarnion ODEs

This project reproduces the common-state comparison in Section 4.3 of the Pentarnion Studio paper. For each equation `p' = W(C,p)` it computes the initial velocity and the state Jacobian at `C = i` and `p₀ = 1 + k + ℓ`. All six equations use the algebra `A₁` (`gamma = 1`) and the ordered basis `(1, i, j, k, ℓ)`. The coordinates are `(w, x, y, z, u)`.

## Run the computation

Open `pentarnion-six-word-odes.pprj` in Studio and run `six-word-odes.p`. Alternatively, with the Studio command-line tools and native toolchain available, run these commands from the project folder.

```text
penta-check six-word-odes.p
penta-run six-word-odes.p
python verify-six-words.py
```

The Studio script writes `results/six-word-values-and-jacobians.csv`. A copy is included so the verification can also be run on its own. The verifier uses Python 3.8 or later and its standard library.

The six ODE declarations are named `flow1` through `flow6`. The script evaluates each native field at the common state, calls `jacobian` on the corresponding ODE with `C` fixed, and compares the results with the coordinate model from `symode` and `symjacobian`. A separate symbolic expansion checks the alternating identity with both `C` and `p` left symbolic.

## Reading the results

Each word contributes five CSV rows, one per output coordinate. The `word` column runs from 1 to 6 in the order shown below. The `component` column runs from 0 to 4 in basis order. The `value` column contains that component of the field. Columns `d_w,d_x,d_y,d_z,d_u` give the corresponding row of its state Jacobian with `C` held fixed.

| Word | Studio expression | Scalar velocity / √2 | j velocity / √2 |
|---|---|---:|---:|
| 1 | `(C*p)*p` | 1 | −2 |
| 2 | `C*(p*p)` | 0 | −2 |
| 3 | `(p*C)*p` | −1 | 0 |
| 4 | `p*(C*p)` | 1 | 0 |
| 5 | `(p*p)*C` | 0 | 2 |
| 6 | `p*(p*C)` | −1 | 2 |

For example, the first Jacobian row of word 1 is `(0, −2, 0, √2, √2)`. The same row of word 2 is `(0, −2, 0, 0, 0)`. Moving the brackets changes the scalar velocity's dependence on the k and ℓ coordinates.

## Independent verification

The Python verifier constructs the algebra directly from its basis multiplication table using exact arithmetic in ℚ(√2). For each word it treats the two copies of `p` as independent arguments of a bilinear map `B`. The Jacobian column in basis direction `e` is `B(e,p₀) + B(p₀,e)`, with `C` fixed in its original position. This supplies exact references for all 30 field entries and 150 Jacobian entries.

The six values obey `W₁ − W₂ + W₃ − W₄ + W₅ − W₆ = 0`; the same alternating sum vanishes entry by entry for the six Jacobians. The verifier checks these identities and reports the differences between the exported values and the independent references.

For the included CSV, the largest absolute differences from the exact reference were **2.51 × 10⁻¹⁶** across the 30 velocity entries and **5.69 × 10⁻¹⁶** across the 150 Jacobian entries. The largest absolute entries in the numerical alternating sums were **1.67 × 10⁻¹⁶** and **1.80 × 10⁻¹⁶**, respectively.
