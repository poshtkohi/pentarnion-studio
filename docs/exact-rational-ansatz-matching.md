# Exact rational ansatz coefficient matching

Use `sympoly("match_rational_ansatz",A,X,options(target=T))` to recover
constant rational coefficients of a prescribed dictionary. Each column of A
is a separate candidate term evaluated in the auxiliary coordinates X.
The entries of A and the target column T are exact rational expressions.
A has one to eight rows and one to sixteen columns. Declare one to four
auxiliary symbols. The target can be a symbolic derivative or any other
exact rational expression of the same height.

For a trigonometric or special-function trajectory, supply its rational
auxiliary expressions and up to six polynomial relations. For example,
associate the auxiliaries u and v with sine and cosine and pass
`relations=u^2+v^2-1`. The operation neither derives such relations
automatically nor assumes that the relations describe a specific analytic
trajectory. The optional `word_labels` string separates column labels
with vertical bars. Every label is preserved in order. Lower each bracketed
word separately with the selected algebra before forming A. Even when two
columns coincide after lowering, both keep separate coefficient slots.

The kernel clears denominators and retains polynomial nonzero guards
including those introduced by prior cancellations. With declared relations
it checks the identities in their localized polynomial ideal. Then it
matches coefficients by exact elimination and checks each returned
coefficient vector independently in the cleared identities. An
`inconsistent` outcome excludes solutions in this identity criterion.
The result alone does not certify all relations of a particular trajectory
or the existence of a real state satisfying the guards.

The first column of `value` is a particular solution. Further columns are
a basis of homogeneous directions. Each row belongs to the corresponding
column of A. The `outcome` distinguishes `unique_match`,
`affine_family`, and `inconsistent`. Read `rank`, `free_count` and
`domain_conditions` for the result scope. These conditions govern the
identity; the returned rational constants do not depend on values of X.
A work limit gives an unresolved outcome.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/exact-rational-ansatz-matching)
