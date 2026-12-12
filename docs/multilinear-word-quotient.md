# Fully bracketed multilinear words and identity quotients

`symadvanced("multilinear_words",d)` enumerates the words of degree
1 through 5 that use the formal variables `x1` through `xd` exactly
once. Each word represents an ordered binary multiplication tree.
The default `permutations="all"` includes all permutations in lexicographic
order. `permutations="fixed"` keeps the leaves in the order `x1` through
`xd`. For each leaf order the larger left branch comes first, then its
subtree words are traversed before the right subtree words. In degree
three and fixed order the listing is `((x1*x2)*x3)|(x1*(x2*x3))`.
The software checks the expected count and uniqueness of the labels.

Pass `identities=symexactmatrix("[1,-1]")` in a fixed-order, degree-three
call to quotient by the span of the difference of those two words. Each
row of the exact rational matrix expresses one assumed relation, using
one coefficient per enumerated word. For orders other than the fixed
degree-three example, inspect `word_labels` before building the matrix.
The `data` field contains the same labels as a structured `words` array.

The result includes `word_count`, `identity_count`, `identity_rank`
and `quotient_dimension`. The column vector `value` gives the one-based
indices of the chosen quotient basis. The exact matrix `projection` has
one row per basis word and one column per original word. Multiply it by
a column of original word coefficients to obtain the corresponding
quotient coordinates. The kernel checks that the projection sends every
supplied relation to zero and that its columns at the chosen basis
indices form the identity. Its checked dimension equals the word count
minus the rank of the relation matrix, so its kernel is exactly the
supplied span. Check `has_projection` before using `projection` when
no identity matrix was supplied. In that case the basis includes every
word and the projection is implicitly the identity.

The quotient allows at most 64 original words and 64 relation rows,
with the standard exact-arithmetic and cancellation budgets. A zero
quotient returns an empty basis and zero-row projection. The constraints
are declarations about a formal vector space. The operation uses only
their rational span at the chosen degree and leaf-order class. Include
permuted versions or other consequences explicitly if they are intended
as additional rows. It performs no substitution closure or test that a
relation holds in a particular algebra. Use `sympoly("word_dependencies",...)`
to certify relations for supplied algebraic coordinate expressions.

[Program and worksheet](../examples/algebra-and-identities/multilinear-word-quotient)
