% An exact rational matrix with a repeated eigenvalue and two invariant factors.
symbolic_matrix A=symexactmatrix("[1,1/2,0,0;0,1,0,0;0,0,2,0;0,0,0,1]");
record form=symadvanced("rational_canonical",A);
assert(form.execution=="completed" && form.evidence=="exact_identity_checked");
assert(form.block_count==2 && form.coefficient_domain=="Q");
assert(symzero(form.invariant_degrees(1,1)-1)=="proved");
assert(symzero(form.invariant_degrees(2,1)-3)=="proved");
assert(symzero(form.minimal_coefficients(1,1)+2)=="proved");
assert(symzero(form.minimal_coefficients(2,1)-5)=="proved");

symbolic_matrix reconstructed=form.similarity*form.value*form.similarity_inverse;
symbolic_matrix residual=reconstructed-A;
assert(symzero(residual(1,2))=="proved");

display("Rational canonical form");
mathdisplay(form.value);
display("Invariant factors, one row per factor, constant term first");
mathdisplay(form.invariant_coefficients);
display("Minimal polynomial coefficients");
mathdisplay(form.minimal_coefficients);
