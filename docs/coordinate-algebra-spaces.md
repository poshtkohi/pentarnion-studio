# Exact fixed-dimension coordinate subalgebras and ideals

`symstructure("coordinate_spaces", A, options(dimension=k,kind=...))`
classifies all spans of exactly `k` vectors selected from the declared basis
of an exact rational algebra `A`. The ambient dimension is 1 through 10
and `k` may include the zero or whole space.

The closure kind chooses which ordered pairs of basis vectors are checked.

| Kind | Required products |
| --- | --- |
| `subalgebra` | Both inputs lie in the candidate. A prescribed unit is optional in the underlying definition and no unit condition is added here. |
| `left_ideal` | An arbitrary algebra vector multiplies a candidate vector on the left. |
| `right_ideal` | A candidate vector multiplies an arbitrary algebra vector on the left. |
| `two_sided_ideal` | Both ideal conditions. |

Bilinearity makes the checked basis tests necessary and sufficient for
closure. A nonzero coefficient outside the candidate excludes it exactly.
The output counts `candidate_count`, `space_count` and `excluded_count`
cover every basis subset of the selected dimension. The `value` matrix
has one 0/1 column per accepted space and one row per ambient basis
vector. The `data` field holds each rejected subset, the ordered offending
basis pair and a nonzero output coefficient. All reported indices are
one-based. Columns follow ascending subset masks, where the first
basis vector is the least significant bit.

This classifies coordinate subspaces relative to the stated basis.
Subspaces spanned by arbitrary linear combinations of those coordinates
can form continuous families and require separate equations or searches.

[Program and worksheet](../examples/algebra-and-identities/coordinate-algebra-spaces)
