% The order-four Gaussian shift requires three successive couplings.
symbolic_matrix modes=symexactmatrix("[0,3;0,2;0,1;0,0]");
symbolic_matrix couplings=symexactmatrix("[1;0;0;1;0;1]");
symbolic_matrix rays=symexactmatrix("[1,0;-1,0]");
record gaussian=symadvanced("irregular_polynomial_connection",modes,couplings,
    options(strict_upper=1,rays=rays,bits=96));
assert(gaussian.outcome=="enclosed" && gaussian.longest_coupling_chain==3);
assert(symtruth(sympredicate("gt",gaussian.value(4,1)-symexact("928/1000")))=="true");
assert(symtruth(sympredicate("lt",gaussian.value(4,2)-symexact("929/1000")))=="true");
display(gaussian.text);

% The ordered integral is -sqrt(pi) despite vanishing net lower coupling.
symbolic_matrix noncommuting_modes=symexactmatrix("[0,1;0,1/2;0,0]");
symbolic_matrix noncommuting_couplings=symexactmatrix("[1,0;0,0;0,1]");
record ordered=symadvanced("irregular_polynomial_connection",noncommuting_modes,noncommuting_couplings,
    options(strict_upper=1,rays=rays,bits=96));
assert(ordered.outcome=="enclosed" && ordered.longest_coupling_chain==2);
assert(symtruth(sympredicate("gt",ordered.value(3,1)+symexact("1773/1000")))=="true");
assert(symtruth(sympredicate("lt",ordered.value(3,2)+symexact("1772/1000")))=="true");
display(ordered.text);
