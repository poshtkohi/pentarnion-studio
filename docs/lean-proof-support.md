# Lean support for exact ordered identities

`PentarnionProof.lean` checks cubic identities over real coordinate vectors
in Hamilton quaternions and in the Pentarnion family at gamma 1. It uses
the ordered bases (1,i,j,k) and (1,i,j,k,ell). Coefficients are rational for
the quaternion table. The Pentarnion table uses rational pairs (a,b) for
a + b√2, including the coefficient √2/2.

Each signed term pairs a rational coefficient with an ordered tree of
`Word.var` and `Word.mul` constructors. `Statement t p` quantifies
over every real assignment of the three variables and asserts the polynomial
sum equals zero. `multilinearCheck` counts the occurrences of each variable in
each term. The accompanying Lean proofs use this count to build a multilinear
map, using the addition and scalar multiplication laws of the frozen
bilinear product. The basis criterion applies to that map. The exhaustive
checker regenerates 64 quaternion or 125 Pentarnion triples and checks every
output coordinate in exact arithmetic. Its real result follows from a proved
embedding using the exact square root. [Mathlib basis criterion](https://leanprover-community.github.io/mathlib4_docs/Mathlib/LinearAlgebra/Multilinear/Basis.html)

A refutation shows that at least one exact residual coordinate is nonzero
for a specific basis tuple. The separate residual theorem checks every
reported coordinate. Lean proves that a nonzero residual pair embeds to a
nonzero real using irrationality of √2.

The generated replay uses kernel decision procedures. The
`#studio_audit` command elaborates the expected mathematical proposition
from the Studio encoding, checks that the declaration is a theorem, compares
its type by definitional equality and checks its transitive axiom set. Its
allowlist is `propext`, `Classical.choice` and `Quot.sound`. Placeholder proofs,
unapproved axioms and axioms introduced by native compilation are rejected.
The local compiler, the pinned imports and Studio's encoding are part of
this trust model. [Lean proof validation](https://lean-lang.org/doc/reference/latest/ValidatingProofs/)

The acceptance fixtures in `tests/lean` include a directly authored
quaternion associativity proposition and the independent residuals 2k and
i + (k−ell)/2. The Pentarnion positive fixture exhaustively checks the sum
of the six associators. Deliberate negative fixtures test changed algebra,
changed brackets, an extra hypothesis, a placeholder, an unapproved axiom,
native compiler trust, a zero witness, an altered residual, missing basis
coverage, and a repeated-variable polynomial.

Run from the Studio checkout with a staged toolbox.

```powershell
$toolbox=(Resolve-Path 'build/windows-release/bin/tools/lean').Path
$work=Join-Path ([IO.Path]::GetTempPath()) 'studio-lean-proof-fixtures'
cmake "-DLEAN=$toolbox/bin/lean.exe" "-DLEAN_IMPORTS=$toolbox/proof/lib/lean" "-DOUTPUT_DIR=$work" -P tests/lean/RunProofFixtures.cmake
```

For a development replay against the pinned mathlib checkout, pass the
already compiled support directory, mathlib's `.lake/build/lib/lean`, and
each dependency's `.lake/build/lib/lean` as the Lean import path. On Unix
the compiler filename is `lean` and Lean uses colon-separated search paths.
The combined six golden audits took 27.42 seconds in the development
replay on Windows with Lean 4.33.1 and mathlib
`0df444a360eaa60ab8c11dca51a86af692955474`.

