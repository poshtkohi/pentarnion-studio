% Exact row and column spaces and affine solutions in Q and Q(sqrt(2)).
use_algebra("A_gamma",gamma=1);
symbolic_matrix A=symexact([0,2,1;3,6,3;0,4,2]);
symbolic_matrix b=symexact([2;9;4]);
record spaces=symadvanced("exact_matrix",A,options(rhs=b));
assert(spaces.execution=="completed");
assert(spaces.evidence=="exact_identity_checked");
assert(spaces.rank==2 && spaces.nullity==1 && spaces.left_nullity==1);
assert(spaces.solution_kind=="affine_family");
assert(symzero(spaces.row_basis(2,3)-symexact("1/2"))=="proved");
assert(symzero(spaces.column_basis(2,2)-6)=="proved");
assert(symzero(spaces.nullspace(2,1)+symexact("1/2"))=="proved");
assert(symzero(spaces.particular(1,1)-1)=="proved");
display("Rational RREF");
mathdisplay(spaces);
display("Column basis, right nullspace, and particular solution");
mathdisplay(spaces.column_basis);
mathdisplay(spaces.nullspace);
mathdisplay(spaces.particular);

record incompatible=symadvanced("exact_matrix",A,options(rhs=symexact([2;9;3])));
assert(incompatible.solution_kind=="inconsistent");
assert(symzero(incompatible.inconsistency_witness(1,1)+2)=="proved");
assert(symzero(incompatible.inconsistency_witness(1,3)-1)=="proved");
display("Row witness for the incompatible right-hand side");
mathdisplay(incompatible.inconsistency_witness);

syms r real;
symbolic_matrix B=[1,r,0;r,2,0];
record extension=sympoly("quadratic_matrix", B, r,
    options(radicand="2",embedding="positive_real",rhs=[3;3*r]));
assert(extension.execution=="completed");
assert(extension.radicand=="2");
assert(extension.rank==1 && extension.nullity==2 && extension.left_nullity==1);
assert(symzero(extension.left_nullspace(1,1)+r)=="proved");
assert(symzero(extension.particular(1,1)-3)=="proved");
display("Exact quadratic-field RREF with r = sqrt(2)");
mathdisplay(extension);
display("Exact nullspace in the declared field");
mathdisplay(extension.nullspace);
record reduced_again=sympoly("quadratic_matrix",extension.row_basis,r,
    options(radicand="2",embedding="positive_real"));
assert(reduced_again.rank==1);
