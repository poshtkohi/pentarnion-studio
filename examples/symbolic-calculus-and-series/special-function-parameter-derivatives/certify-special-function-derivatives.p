% Each rectangle has a real row and an imaginary row.
use_algebra("A_gamma",gamma=1);
symbolic_matrix z=symexactmatrix("[1/2,1/2;0,0]");
% The three parameter rows hold a, b, and c.
symbolic_matrix abcs=symexactmatrix("[0,0,0,0;1,1,0,0;1,1,0,0]");
record d=symadvanced("special_function_enclosure",z,
    options(function="hypergeometric_2f1",parameters=abcs,parameter=1,order=1,bits=192));
assert(d.evidence=="interval_certified" && d.derivative_order==1);
assert(symtruth(sympredicate("gt",d.value(1,1)-symexact("693/1000")))=="true");
assert(symtruth(sympredicate("lt",d.value(1,2)-symexact("347/500")))=="true");
assert(symtruth(sympredicate("lt",d.value(1,2)-d.value(1,1)-symexact("1/2^140")))=="true");
display(d.text);

% J_0(z) has second derivative -1/2 at zero.
symbolic_matrix origin=symexactmatrix("[0,0;0,0]");
symbolic_matrix nu=symexactmatrix("[0,0,0,0]");
record bessel=symadvanced("special_function_enclosure",origin,
    options(function="bessel_j",parameters=nu,order=2,bits=192));
assert(bessel.outcome=="enclosed");
assert(symtruth(sympredicate("le",bessel.value(1,1)+symexact("1/2")))=="true");
assert(symtruth(sympredicate("ge",bessel.value(1,2)+symexact("1/2")))=="true");
display(bessel.text);

% The a derivative of Hurwitz zeta(0,a) equals -1.
symbolic_matrix a=symexactmatrix("[2,2,0,0]");
record zeroOrder=symadvanced("special_function_enclosure",origin,
    options(function="hurwitz_zeta",parameters=a,parameter=1,order=1,bits=192));
assert(zeroOrder.outcome=="enclosed");
assert(symtruth(sympredicate("le",zeroOrder.value(1,1)+1))=="true");
assert(symtruth(sympredicate("ge",zeroOrder.value(1,2)+1))=="true");
display(zeroOrder.text);

% The Gauss principal cut starts at z=1 on the real axis.
symbolic_matrix cut=symexactmatrix("[2,3;-1/10,1/10]");
record blocked=symadvanced("special_function_enclosure",cut,
    options(function="hypergeometric_2f1",parameters=abcs));
assert(blocked.outcome=="inconclusive" && blocked.has_value==0);
display(blocked.diagnostic);
