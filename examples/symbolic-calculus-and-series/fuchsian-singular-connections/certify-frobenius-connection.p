% These residues do not commute. The connection uses pole-normalized bases on both sides.
use_algebra("A_gamma",gamma=1);
symbolic_matrix path=symexactmatrix("[1/16,0;15/16,0]");
symbolic_matrix poles=symexactmatrix("[0,0;1,0]");
symbolic_matrix residues=symexactmatrix("[1/2,0;0,0;1/2,-1/2;0,0]");
symbolic_matrix left_basis=symexactmatrix("[1,0;0,1]");
symbolic_matrix right_basis=symexactmatrix("[1,1;0,1]");
symbolic_matrix exponents=symexactmatrix("[1/2;0]");
record connection=symadvanced("fuchsian_singular_connection",path,poles,residues,
    options(left_basis=left_basis,right_basis=right_basis,left_exponents=exponents,right_exponents=exponents));
assert(connection.outcome=="enclosed" && connection.evidence=="interval_certified");
assert(connection.left_series_order>0 && connection.right_series_order>0);
% The (1,1) coefficient is -i when log(z-1) uses its upper trace.
assert(symtruth(sympredicate("gt",connection.value(1,3)+symexact("1001/1000")))=="true");
assert(symtruth(sympredicate("lt",connection.value(1,4)+symexact("999/1000")))=="true");
record lower=symadvanced("fuchsian_singular_connection",path,poles,residues,
    options(left_basis=left_basis,right_basis=right_basis,left_exponents=exponents,right_exponents=exponents,right_cut_side=-1));
assert(lower.outcome=="enclosed" && lower.right_cut_side==-1);
assert(symtruth(sympredicate("gt",lower.value(1,3)-symexact("999/1000")))=="true");
assert(symtruth(sympredicate("lt",lower.value(1,4)-symexact("1001/1000")))=="true");
display(connection.text);
display(lower.text);

% Integer exponent gaps are admissible when the residues preserve eigenspaces.
symbolic_matrix diagonal_residues=symexactmatrix("[1,0;0,0;1,0;0,0]");
symbolic_matrix integer_exponents=symexactmatrix("[1;0]");
record resonant=symadvanced("fuchsian_singular_connection",path,poles,diagonal_residues,
    options(left_basis=left_basis,right_basis=left_basis,left_exponents=integer_exponents,right_exponents=integer_exponents));
assert(resonant.outcome=="enclosed" && resonant.left_commuting_resonance==1 && resonant.right_commuting_resonance==1);
assert(symtruth(sympredicate("gt",resonant.value(1,1)+symexact("1001/1000")))=="true");
assert(symtruth(sympredicate("lt",resonant.value(1,2)+symexact("999/1000")))=="true");
