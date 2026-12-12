use_algebra("A_gamma",gamma=1);
symbolic_matrix path=symexactmatrix("[1/16,0;15/16,0]");
symbolic_matrix poles=symexactmatrix("[0,0;1,0]");
symbolic_matrix residues=symexactmatrix("[1,0;0,0;1,1;0,0]");
symbolic_matrix left_basis=symexactmatrix("[1,0;0,1]");
symbolic_matrix right_basis=symexactmatrix("[1,-1;0,1]");
symbolic_matrix powers=symexactmatrix("[1;0]");
record upper=symadvanced("fuchsian_singular_connection",path,poles,residues,
    options(left_basis=left_basis,right_basis=right_basis,left_exponents=powers,right_exponents=powers));
assert(upper.outcome=="enclosed" && upper.evidence=="interval_certified");
assert(upper.left_logarithmic_normal_form==1 && upper.right_logarithmic_normal_form==1);
% The independent triangular primitive gives C(1,2)=-2+i*pi.
assert(symtruth(sympredicate("gt",upper.value(2,1)+symexact("2001/1000")))=="true");
assert(symtruth(sympredicate("lt",upper.value(2,2)+symexact("1999/1000")))=="true");
assert(symtruth(sympredicate("gt",upper.value(2,3)-symexact("314/100")))=="true");
assert(symtruth(sympredicate("lt",upper.value(2,4)-symexact("315/100")))=="true");
record lower=symadvanced("fuchsian_singular_connection",path,poles,residues,
    options(left_basis=left_basis,right_basis=right_basis,left_exponents=powers,right_exponents=powers,right_cut_side=-1));
assert(lower.outcome=="enclosed");
assert(symtruth(sympredicate("gt",lower.value(2,3)+symexact("315/100")))=="true");
assert(symtruth(sympredicate("lt",lower.value(2,4)+symexact("314/100")))=="true");
display(upper.text);
display(lower.text);
