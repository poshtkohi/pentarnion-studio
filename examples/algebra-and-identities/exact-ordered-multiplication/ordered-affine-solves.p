algebra A=import_algebra("ordered-product-table.json");
symbolic_matrix b_coordinates=symexactmatrix("[0;0;1/3]");
p=symfromcomponents(symexactmatrix("[0;1;0]"),A);
b=symfromcomponents(b_coordinates,A);

% In this table u*v=v, while v*u=0. Multiplication order changes solvability.
record left=symstructure("solve_left",A,options(multiplier=p,rhs=b));
assert(left.has_solution==1 && left.solve_kind=="affine_family" && left.nullity==1);
x=symfromcomponents(left.value,A);
symbolic_matrix direct=symcomponents(p*x)-b_coordinates;
assert(symzero(direct(1,1))=="proved" && symzero(direct(2,1))=="proved" && symzero(direct(3,1))=="proved");
null_direction=symfromcomponents(left.nullspace,A);
symbolic_matrix zero_direction=symcomponents(p*null_direction);
assert(symzero(zero_direction(1,1))=="proved" && symzero(zero_direction(2,1))=="proved" && symzero(zero_direction(3,1))=="proved");
mathdisplay(left.value);
mathdisplay(left.nullspace);

record right=symstructure("solve_right",A,options(multiplier=p,rhs=b));
assert(right.has_solution==0 && right.solve_kind=="inconsistent" && right.rank==1);
assert(symzero(right.witness_pairing-rational("1/3"))=="proved");
mathdisplay(right.left_witness);

record unique=symstructure("solve_left",A,options(multiplier=symexactmatrix("[1;1;0]"),rhs=b));
symbolic_matrix exact_solution=unique.value;
assert(unique.solve_kind=="unique" && symzero(exact_solution(3,1)-rational("1/6"))=="proved");
mathdisplay(exact_solution);
