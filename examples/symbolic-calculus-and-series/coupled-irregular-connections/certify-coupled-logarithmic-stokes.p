% There is no direct 1-to-3 term. The logarithmic Stokes term comes from the two couplings.
symbolic_matrix modes=symexactmatrix("[2,0;1,0;0,0]");
symbolic_matrix coupling=symexactmatrix("[1;0;1]");
symbolic_matrix ray=symexactmatrix("[1,0]");
record forward=symadvanced("coupled_stokes_connection",modes,coupling,options(direction=ray));
assert(forward.outcome=="enclosed" && forward.matrix_order==3);
assert(symtruth(sympredicate("gt",forward.value(3,1)+symexact("19740/1000")))=="true");
assert(symtruth(sympredicate("lt",forward.value(3,2)+symexact("19739/1000")))=="true");

% The inverse includes the product of the adjacent Stokes entries.
record inverse=symadvanced("coupled_stokes_connection",modes,coupling,options(direction=ray,orientation=-1));
assert(inverse.outcome=="enclosed" && inverse.orientation==-1);
assert(symtruth(sympredicate("gt",inverse.value(3,1)+symexact("19740/1000")))=="true");
assert(symtruth(sympredicate("lt",inverse.value(3,2)+symexact("19739/1000")))=="true");

% Quadratic couplings add the exact polynomial convolution to the logarithm term.
symbolic_matrix polynomial_modes=symexactmatrix("[4,0;1,0;0,0]");
symbolic_matrix quadratic=symexactmatrix("[0,1;0,0;0,1]");
record polynomial=symadvanced("coupled_stokes_connection",polynomial_modes,quadratic,options(direction=ray));
assert(polynomial.outcome=="enclosed");
assert(symtruth(sympredicate("gt",polynomial.value(3,3)-symexact("45841/1000")))=="true");
assert(symtruth(sympredicate("lt",polynomial.value(3,4)-symexact("45842/1000")))=="true");
% Three successive couplings work when exact pole cancellation makes the inner corrections analytic.
symbolic_matrix deep_modes=symexactmatrix("[3,0;2,0;1,0;0,0]");
symbolic_matrix deep_coefficients=symexactmatrix("[1,0;0,0;0,0;1,-1;0,0;1,-1]");
record deep=symadvanced("coupled_stokes_connection",deep_modes,deep_coefficients,options(direction=ray));
assert(deep.outcome=="enclosed");
assert(symtruth(sympredicate("gt",deep.value(4,3)-symexact("14137/1000")))=="true");
assert(symtruth(sympredicate("lt",deep.value(4,4)-symexact("14138/1000")))=="true");
display(forward.borel_certificate);
