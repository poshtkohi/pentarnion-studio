use_algebra("A_gamma",gamma=1);
symbolic_matrix path=symexactmatrix("[1/16,0;15/16,0]");
symbolic_matrix poles=symexactmatrix("[0,0;1,0]");
symbolic_matrix residues=symexactmatrix("[0,1;0,0;0,0;0,1]");
symbolic_matrix basis=symexactmatrix("[1,0;0,1]");
symbolic_matrix left_exponents=symexactmatrix("[0;0]");
symbolic_matrix right_exponents=symexactmatrix("[0;1]");
symbolic_matrix jordan=symexactmatrix("[0,1;0,0]");
record connection=symadvanced("fuchsian_singular_connection",path,poles,residues,
    options(left_basis=basis,right_basis=basis,left_exponents=left_exponents,
            right_exponents=right_exponents,left_jordan=jordan));
assert(connection.outcome=="enclosed" && connection.evidence=="interval_certified");
assert(connection.left_jordan_index==2 && connection.right_jordan_index==1);
assert(connection.left_logarithmic_normal_form==1);
% The independent triangular solution gives C=[1,-1;0,-1].
assert(symtruth(sympredicate("gt",connection.value(1,1)-symexact("999/1000")))=="true");
assert(symtruth(sympredicate("lt",connection.value(1,2)-symexact("1001/1000")))=="true");
assert(symtruth(sympredicate("gt",connection.value(2,1)+symexact("1001/1000")))=="true");
assert(symtruth(sympredicate("lt",connection.value(2,2)+symexact("999/1000")))=="true");
assert(symtruth(sympredicate("gt",connection.value(4,1)+symexact("1001/1000")))=="true");
assert(symtruth(sympredicate("lt",connection.value(4,2)+symexact("999/1000")))=="true");
display(connection.text);
mathdisplay(connection.value);
