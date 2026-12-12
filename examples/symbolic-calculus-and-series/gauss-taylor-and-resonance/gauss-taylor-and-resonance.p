% Exact normalized coefficients of the Gauss hypergeometric equation.
use_algebra("A_gamma",gamma=1);
record regular=symadvanced("gauss_series",symexact("1/2"),symexact("1/2"),1,options(order=8));
assert(regular.outcome=="regular_truncation");
assert(regular.verification=="exact_residual_verified");
assert(symzero(regular.value(3,1)-symexact("9/64"))=="proved");

% When a=-2 and b=c=1 the complete polynomial is (1-z)^2.
record finite=symadvanced("gauss_series",-2,1,1,options(order=4));
assert(finite.outcome=="terminating_polynomial");
assert(finite.polynomial_degree==2);
mathdisplay(finite.value);

% c=0 creates a singular equation. Here its RHS vanishes and u[1] is free.
record family=symadvanced("gauss_series",0,1,0,options(order=5));
assert(family.outcome=="resonant_family");
assert(family.free_starts_at==1);
assert(symzero(family.value(3,2)-1)=="proved");
mathdisplay(family.value);

% Replacing a by 1 obstructs normalization y(0)=1.
record obstructed=symadvanced("gauss_series",1,1,0);
assert(obstructed.outcome=="resonant_obstruction");
assert(obstructed.compatibility_residual=="-1");
assert(obstructed.has_value==0);
display(obstructed.text);
