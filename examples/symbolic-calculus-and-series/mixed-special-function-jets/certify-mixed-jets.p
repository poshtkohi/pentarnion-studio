use_algebra("A_gamma",gamma=1);
symbolic_matrix zero=symexactmatrix("[0,0;0,0]");
symbolic_matrix kummer=symexactmatrix("[1,1,0,0;2,2,0,0]");
record mixed=symadvanced("special_function_enclosure",zero,
    options(function="hypergeometric_1f1",parameters=kummer,derivatives=symexact([1;1;1]),bits=192));
assert(mixed.outcome=="enclosed" && mixed.evidence=="interval_certified");
assert(mixed.derivative_order==3 && mixed.derivative_parameter==-1);
% The mixed partial d_z d_a d_b 1F1(a;b;z) is -1/4 at (z,a,b)=(0,1,2).
assert(symtruth(sympredicate("gt",mixed.value(1,1)+symexact("251/1000")))=="true");
assert(symtruth(sympredicate("lt",mixed.value(1,2)+symexact("249/1000")))=="true");
mathdisplay(mixed.value);

symbolic_matrix shift=symexactmatrix("[1,1,0,0]");
record hurwitz=symadvanced("special_function_enclosure",zero,
    options(function="hurwitz_zeta",parameters=shift,derivatives=symexact([1;1]),bits=192));
assert(hurwitz.outcome=="enclosed");
% The mixed derivative at s=0 and a=1 is minus Euler's constant.
assert(symtruth(sympredicate("gt",hurwitz.value(1,1)+symexact("578/1000")))=="true");
assert(symtruth(sympredicate("lt",hurwitz.value(1,2)+symexact("577/1000")))=="true");

symbolic_matrix x=symexactmatrix("[16,16;0,0]");
record expansion=symadvanced("special_function_enclosure",x,
    options(function="erfcx_asymptotic",terms=12,bits=192));
assert(expansion.outcome=="enclosed" && expansion.asymptotic_terms==12);
assert(symtruth(sympredicate("gt",expansion.value(1,1)-symexact("35/1000")))=="true");
assert(symtruth(sympredicate("lt",expansion.value(1,2)-symexact("36/1000")))=="true");
mathdisplay(expansion.value);
