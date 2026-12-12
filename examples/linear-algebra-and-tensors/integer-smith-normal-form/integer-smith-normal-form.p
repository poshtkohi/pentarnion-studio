% The columns of A present relations in a finitely generated abelian group.
symbolic_matrix A=symexact([-4,-6;2,8;6,14]);
record form=symadvanced("smith_form",A);

assert(form.execution=="completed" && form.evidence=="exact_identity_checked");
assert(form.rank==2 && form.coefficient_domain=="Z");
assert(form.left_transform_determinant==1 || form.left_transform_determinant==-1);
assert(form.right_transform_determinant==1 || form.right_transform_determinant==-1);
assert(symzero(form.invariant_factors(1,1)-2)=="proved");
assert(symzero(form.invariant_factors(2,1)-10)=="proved");

symbolic_matrix residual=form.left_transform*A*form.right_transform-form.value;
assert(symzero(residual(1,1)^2+residual(1,2)^2+residual(2,1)^2+residual(2,2)^2+
               residual(3,1)^2+residual(3,2)^2)=="proved");

display("Smith normal form");
mathdisplay(form.value);
display("Invariant factors 2 and 10, with one free generator");
mathdisplay(form.invariant_factors);
display("Unimodular left transform");
mathdisplay(form.left_transform);
display("Unimodular right transform");
mathdisplay(form.right_transform);
