% A row lattice coefficient that vanishes in GF(7).
symbolic_matrix A=symexact([7,-3,5;14,1,10]);
record result=symadvanced("modular_matrix",A,options(prime=7));
assert(result.execution=="completed" && result.evidence=="exact_identity_checked");
assert(result.prime==7 && result.rank==1 && result.nullity==2);
assert(symzero(result.value(1,2)-1)=="proved" && symzero(result.value(1,3)-3)=="proved");

% Inputs built from the exact residue representatives certify congruences.
symbolic_matrix row_residual=result.row_transform*A-result.value;
symbolic_matrix kernel_residual=A*result.nullspace;
symbolic_matrix inverse_residual=result.row_transform*result.row_transform_inverse-symexact([1,0;0,1]);
record row_check=symadvanced("modular_matrix",row_residual,options(prime=7));
record kernel_check=symadvanced("modular_matrix",kernel_residual,options(prime=7));
record inverse_check=symadvanced("modular_matrix",inverse_residual,options(prime=7));
assert(row_check.rank==0 && kernel_check.rank==0 && inverse_check.rank==0);

display("Reduced row echelon form over GF(7)");
mathdisplay(result);
display("Right nullspace basis over GF(7)");
mathdisplay(result.nullspace);

% Reduction never converts a large exact coefficient to binary64.
record divisible=symadvanced("modular_matrix",symexact("2^200+3"),options(prime=7));
assert(divisible.rank==0);
record composite=symadvanced("modular_matrix",A,options(prime=14));
assert(composite.execution=="unsupported" && composite.has_value==0);
