syms x y u v mu nu real;
symbolic s=x*x+y*y;
symbolic t=u*u+2*v*v;
symbolic a=mu-2*s-t;
symbolic b=nu-s-3*t;
record h=sympoly("certify_double_hopf",[a*x-y;a*y+x;b*u-2*v;b*v+u],
    [x;y;u;v],options(parameters=[mu;nu],radii_squared=symexactmatrix("[1/4;1/2]")));
assert(h.outcome=="verified" && h.hopf_certified==1 && h.torus_stability=="attracting");
assert(symzero(h.value(1,1))=="proved" && symzero(h.value(2,1))=="proved");
assert(symzero(h.value(1,2)-1)=="proved" && symzero(h.value(2,2)-symexact("7/4"))=="proved");
assert(symzero(h.modal_frequencies_squared(2)-2)=="proved");
mathdisplay(h.torus_radial_jacobian);
