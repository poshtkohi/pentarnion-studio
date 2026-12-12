# Exact quadratic coefficient fields

Each pair of exact rational numbers `[a,b]` encodes `a+b*r`, where `r*r=d` and the chosen embedding identifies `r`. The radicand must be an exact nonsquare nonzero rational. Provide an integer or a quoted decimal or fraction. Choose `positive_real` or `negative_real` for positive radicands. Choose `positive_imaginary` or `negative_imaginary` for negative radicands. The result records the signed embedded generator and exact rational pairs.

- `sympoly("quadratic_field", expressions, r, options(radicand="2",embedding="positive_real"))` returns a pair for each supplied expression, with matrix inputs traversed in row order. The chosen generator may occur in the input formula. A principal square root of a rational can be included if it lies in the stated real extension.
- `sympoly("quadratic_linsolve", A, r, options(radicand="2",embedding="positive_real",dimension=2,rhs=b))` accepts an exact square matrix through dimension 16. The result reports the exact rank, nullity and nullspace basis in its data record. The coefficient pairs in `value` describe a verified particular solution when the system is compatible.
- `sympoly("quadratic_polydivide", p, [r;x], options(radicand="2",embedding="positive_real",rhs=q))` divides in one indeterminate through degree 128. Each row contains the quotient pair followed by the remainder pair for one degree, starting with the constant term. The implementation checks the original dividend against the reconstructed result exactly.

All arithmetic uses rational components. The bound is 4096 bits per reduced rational component. Input domain conditions must be verifiable as closed expressions in the chosen field. Division by zero and unsupported radicals produce a capability diagnostic.

The paired program and worksheet use the actual ordered Pentarnion table at gamma=1 to reduce the coefficients of `i*j` in the positive real embedding of `Q(sqrt(2))`.
