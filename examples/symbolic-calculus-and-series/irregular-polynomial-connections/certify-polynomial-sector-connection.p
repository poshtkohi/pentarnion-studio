% The two sector frames for P_1(u)=u^2+2*u, P_2(u)=0 differ by e*sqrt(pi).
symbolic_matrix modes=symexactmatrix("[2,1;0,0]");
symbolic_matrix coupling=symexactmatrix("[1]");
symbolic_matrix rays=symexactmatrix("[1,0;-1,0]");
record gaussian=symadvanced("irregular_polynomial_connection",modes,coupling,options(split=1,rays=rays,bits=128));
assert(gaussian.outcome=="enclosed" && gaussian.common_pullback_degree==1);
assert(symtruth(sympredicate("gt",gaussian.value(2,1)-symexact("4817/1000")))=="true");
assert(symtruth(sympredicate("lt",gaussian.value(2,2)-symexact("4819/1000")))=="true");
display(gaussian.text);

% Under w=u^2 the quartic example pulls back the same normalized Gaussian connection.
symbolic_matrix quartic_modes=symexactmatrix("[0,2,0,1;0,0,0,0]");
symbolic_matrix quartic_coupling=symexactmatrix("[2]");
symbolic_matrix quartic_rays=symexactmatrix("[1,0;0,1]");
symbolic_matrix origin=symexactmatrix("[0,0]");
record ramified=symadvanced("irregular_polynomial_connection",quartic_modes,quartic_coupling,
    options(split=1,rays=quartic_rays,bridge=origin,min_power=1,bits=128));
assert(ramified.outcome=="enclosed" && ramified.common_pullback_degree==2);
assert(symtruth(sympredicate("gt",ramified.value(2,1)-symexact("4817/1000")))=="true");
assert(symtruth(sympredicate("lt",ramified.value(2,2)-symexact("4819/1000")))=="true");
display(ramified.text);
