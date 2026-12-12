# Ordered expression-tree ranking

Open [the ranker project](../examples/machine-learning/ml-expression-tree-ranker/project.pprj) with
the optional CPU or CUDA ML toolbox. Run `ordered-identity-ranker.p`. Set
`target="quaternion"` to run the Hamilton control. Set `device="cuda:0"` to
require CUDA. The exact verifier always runs on the CPU.

## Model and evidence

A candidate is a signed sum of explicitly ordered, fully bracketed monomials
claimed to be zero. The portable `StudioOrderedIdentity` version 1 document
records a SHA-256 claim identifier, an algebra and table identifier, ordered
basis, coefficient field, gamma when applicable, formal variables, one-based
nodes, and ordered signed root terms. Exact verdicts with an optional basis
witness and exact residual live in a separate `exact` field. For a Pentarnion
coordinate, a residual pair `[a,b]` means the rational number `a` plus
`b*sqrt(2)`. The exact table is fixed at gamma 1.

The compact public layout uses one-based offsets with final sentinel count+1.
A product has two strictly earlier children in the same candidate. Every node
must be reachable from a declared root. Separate leaf occurrences may have the
same mathematical variable and token, but each occurrence has its own node.
An explicitly reused node index denotes sharing. The optional ML toolbox
converts that host layout into fixed-width batched numerical plans. See the
[primitive guide](ml-expression-tree-primitives.md) for axis details.

## Changing the model

Edit `compose_tree` to replace the left/right composition, or edit
`ordered_score` to change the term aggregation and score. The example uses
different trainable left and right matrices, shared across all four passes.
The token embedding is shared by all occurrences and all expressions. The
output is a trainable intercept minus the squared projection of the signed
root sum. Only the training split supplies logits targets. Replace `loss` in
`mlfit` with a different built-in loss or a checked two-tensor `.p` function.
Both a fresh trained model and a reloaded one score the held-out inputs, and
their results are compared before ranking.

The fixed three-symbol vocabulary is x, y, z, with no fitted encoding and no
algebra ID, verdict, witness, verifier work, source family, or baseline rank
in the model inputs. Each target is trained and ranked separately. The pilot
uses small source-template groups and verifies that there is no cross-split
overlap after exact normalization under variable renaming and a common
nonzero scale or sign. Training for Pentarnions includes exact fourth and
fifth powers so the positive cubic polarization can remain held out. This
deliberate, small split supports an end-to-end check, not an estimate of
generalization to new identity families.

## Exact policy and budget

For a multilinear claim each monomial must be linear in all declared formal
variables. A zero result on all 64 Hamilton or 125 Pentarnion ordered basis
triples proves the corresponding real identity, with rational coefficients for
Hamilton and exact radical arithmetic for the Pentarnion basis. A concrete
nonzero residual proves the negation. The repeated-variable fixture is unresolved
under the multilinear policy. Bounded Pentarnion training powers are labeled by
the existing exact symbolic coefficient expansion instead.

The comparison predeclares three candidate checks per ordering and at most 125
basis substitutions per candidate. The baseline sorts by node count. The
learned ranker sorts by descending score. Both break ties with the same stable
claim ID and use the same verifier and limits. The report records proven,
disproved, unresolved, basis tuples, native work units and wall time separately
for each run. The class-balance audit is performed separately after both budgeted
runs and excluded from their work and wall times. Group IDs and evaluation labels are available for auditing
outside the features. These are counts of verified claims, with no independence
or novelty claim. General enumeration continues to support words up to degree
five, and the existing 64-word/64-row quotient bound is unchanged.

The script writes the model checkpoint, report, and `ranked.evidence.json`.
The checkpoint stores the immutable algebra and fixed feature recipe through
`mlbuild(...,options(context=...))`. Use `mlcontext(model)` to read it. Reload
validates the context against the original model schema.
The last file can be read by core Studio using `identity_load` and replayed
with the [Lean toolbox](lean-ordered-evidence.md) without ML.

## Reproduction

```powershell
cmake --build build/windows-release --target penta-run penta_ml_tree_language_tests penta_ordered_evidence_tests
ctest --test-dir build/windows-release -R '^(ml_tree_|ordered_evidence_core$)' --output-on-failure
& "build/windows-release/bin/penta-run.exe" "examples/machine-learning/ml-expression-tree-ranker/ordered-identity-ranker.p"
```

Use separate writable working copies of the example for each target and device
to retain their sidecars. The study uses seed 1907, 48 epochs and batches of at most 5 samples.


## Observed Windows comparison

| Algebra | Ordering | Proven | Disproved | Unresolved | Native verifier work | CPU trial wall time |
|---|---|---:|---:|---:|---:|---:|
| Pentarnion, gamma 1 | Shortest first | 0 | 2 | 1 | 2,402 | 0.66 ms |
| Pentarnion, gamma 1 | Learned | 0 | 2 | 1 | 4,057 | 0.93 ms |
| Hamilton quaternion | Shortest first | 1 | 2 | 0 | 1,152 | 0.22 ms |
| Hamilton quaternion | Learned | 1 | 2 | 0 | 4,992 | 0.63 ms |

Within the same three-check budget, verified counts were equal. The baseline
used fewer verifier work units for both algebras. Wall times can
vary between runs, and work units are meaningful within a target. A strict
CUDA run on an RTX PRO 4000 Blackwell reproduced the outcomes and work counts.
The final float64 training loss was 0.0702233717461815 for Pentarnions and
0.125204870776109 for quaternions on both devices.

The counts below list proven, disproved and unresolved candidates,
respectively. Pentarnion training had 2, 8, 0 and hold-out had 1, 4, 1.
Quaternion training had 2, 4, 0 and hold-out had 2, 3, 1.
