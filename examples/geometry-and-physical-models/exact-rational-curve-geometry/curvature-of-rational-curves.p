syms t real;
symbolic d=1+t^2;
record circle=sympoly("curve_geometry",[(1-t^2)/d;2*t/d;0],t);
assert(circle.curve_status=="verified_on_regular_domain");
assert(symzero(circle.curvature_squared-1)=="proved");
mathdisplay(circle.curvature_vector);

% A nonplanar cubic has speed one and squared curvature four at zero.
record cubic=sympoly("curve_geometry",[t;t^2;t^3],t);
assert(symnumeric(cubic.speed_squared,options(t=0))==1);
assert(abs(symnumeric(cubic.curvature_squared,options(t=0))-4)<1e-13);
mathdisplay(cubic.curvature_squared);

% A polynomial cusp exposes the zero-speed guard.
record cusp=sympoly("curve_geometry",[t^2;t^3;0],t);
assert(cusp.curve_status=="verified_on_regular_domain");
mathdisplay(cusp.curvature_squared);
