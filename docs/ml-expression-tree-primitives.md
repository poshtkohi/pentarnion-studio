# Ordered expression tree features for ML

`mltreeplan(kind,left_child,right_child,token,node_offset,root,coefficient,term_offset,options(...))` prepares structural features from a packed forest. The eight positional inputs are native real vectors. Use a fixed mathematical vocabulary and keep the original variable identities and exact coefficients in the portable evidence. A token number is an embedding-table row, rather than a node address.

| Field | Contract |
|---|---|
| Node and term offsets | Each vector has B + 1 entries. It begins at 1, increases strictly, and ends at its packed length plus 1. |
| Kind 1 | A leaf with both child entries zero and a one-based token index. |
| Kind 2 | An ordered product with token zero and two one-based absolute child positions. Both children must belong to the current sample and precede the parent. |
| Roots and coefficients | Each term points to an absolute node in the current sample and has a finite nonzero numeric coefficient. Nodes must all be reachable from some term root. |

A leaf occurrence has its own node position even if its embedding token is reused. Passing the same position as both children intentionally shares the node. The backward pass accumulates both contributions. A coefficient used here is a floating feature. The independent verifier reads the exact coefficient from the portable candidate.

Options are `vocabulary=V` (required, 1 through 256), `width=N` (optional, through 128 nodes per sample), `terms=T` (optional, through 128 terms per sample), and `depth=D` (optional maximum, 0 through 32). Use the same padding and vocabulary for all related datasets. If omitted, the padding is the largest sample width or term count. Plans hold up to 256 samples and also obey the usual native tensor limits and the ML byte budget.

| Native result | Shape | Meaning |
|---|---|---|
| `tokens` | `[B,N,V]` | One-hot lookup rows for leaf nodes. |
| `left`, `right` | `[B,N,N]` | Ordered child selection at each product row. |
| `branches` | `[B,N,1]` | Product-row mask. |
| `roots` | `[B,1,N]` | Signed selector, with duplicate root weights added in the same node slot. |
| `term_roots` | `[B,T,N]` | Root selectors in the original term order. |
| `term_weights` | `[B,1,T]` | Coefficients in the original term order. |

The plan also reports `samples`, `width`, `depth`, `terms` and `vocabulary`. The planned fields contain no labels, verifier state, counterexamples or exact-check cost. This dense bounded pilot is independent of the ML provider until the plan is imported as resident tensors.

Import the desired fields with `mltensor` and put the sample axis first. Use `mlpagematmul` for the last two matrix axes with broadcasting across the leading axes. Both operands must be resident on the same device with the same floating dtype. Given embedding matrix `E` of shape `[V,F]`, the initial state is `mlpagematmul(tokens,E)` of shape `[B,N,F]`. Each explicit composition layer can implement:

```p
function mltensor compose(mltensor h,mltensor h0,mltensor lhs,mltensor rhs,
                          mltensor bmask,mltensor wl,mltensor wr,mltensor bias) {
    mltensor lc=mlpagematmul(mlpagematmul(lhs,h),wl);
    mltensor rc=mlpagematmul(mlpagematmul(rhs,h),wr);
    return h0+mlmul(bmask,mltanh(lc+rc+bias));
}
```

The separate left and right matrices have shape `[F,F]`. A `[1,F]` bias broadcasts in the pointwise operation. Each iteration restores every leaf and updates each product with the previous child states. After D iterations, a product at depth at most D has received its final child states. Use an explicit number of layer calls in the checked model. To change the composition, edit this .p function and rebuild the model with the same tensor roles.

A `[F,1]` readout and `roots` produce `[B,1,1]` scores using `mlpagematmul(mlpagematmul(roots,h),readout)`. To preserve individual term scores and their term positions, use `mlpagematmul(term_roots,h)` followed by the readout and `mlpagematmul(term_weights,per_term_scores)`. Floating reductions can differ slightly across devices. The ordering is a research aid. It carries no exact verdict.



## Verification

Build and run the focused test using the established ML profile.

```powershell
cmake --build build/windows-release --target penta_ml_tree_language_tests
ctest --test-dir build/windows-release -R '^ml_tree_' --output-on-failure
& build/windows-release/bin/penta_ml_tree_language_tests.exe cuda build/windows-release/bin/modules
```

The last command requires a real CUDA device. The fixture checks asymmetric
hand-calculated scores for xy, yx, (xy)z and x(yz), per-tree evaluation,
reordered batches and uneven depths. It checks the analytic embedding
gradient for two separate occurrences and an intentionally shared node.
It also rejects eleven invalid layouts and checks signed coefficients and
padding in the per-term and fused arrays.

On Windows x64, the focused staged build passed on the CPU profile and
on hardware CUDA in float64 at absolute tolerance 2e-12 and float32 at
3e-6. The provider-absent test passed for native planning and for the
diagnostic when the script requests a resident tensor.

