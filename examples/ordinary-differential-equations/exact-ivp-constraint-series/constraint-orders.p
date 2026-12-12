% The same initial data satisfy one constraint and violate two at different orders.
syms x y real;
symbolic_matrix initial=symexactmatrix("[1;0]");
record test=sympoly("ode_taylor",[-y;x],[x;y],
    options(initial=initial,degree=4,constraints=[x^2+y^2-1;y^3;y^2]));
assert(test.compatibility=="incompatible" && test.first_failed_constraint==3);
assert(test.first_failure_order==2 && symzero(test.constraint_residuals(3,3)-1)=="proved");
mathdisplay(test.constraint_residuals);

% A truncated compatible prefix makes no claim about higher orders.
record prefix=sympoly("ode_taylor",[-y;x],[x;y],options(initial=initial,degree=1,constraints=y^2));
assert(prefix.compatibility=="compatible_through_degree" && prefix.first_failure_order==-1);

% The invariant circle's constraint vanishes through the requested higher order.
record invariant=sympoly("ode_taylor",[-y;x],[x;y],
    options(initial=initial,degree=8,constraints=x^2+y^2-1));
assert(invariant.compatibility=="compatible_through_degree");
