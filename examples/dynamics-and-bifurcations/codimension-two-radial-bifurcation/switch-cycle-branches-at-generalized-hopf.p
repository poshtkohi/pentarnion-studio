syms x y z mu nu real;
symbolic radius2=x*x+y*y;
symbolic drift=2*mu+nu-1+(mu-2*nu+2)*radius2-radius2^2;
record h=sympoly("certify_generalized_hopf",[drift*x-2*y+z;drift*y+2*x;-2*z+z*z],
    [x;y;z],options(parameters=[mu;nu],switch_radius2=symexact("1/4")));
assert(h.hopf_certified==1 && h.transverse_dimension==1 && h.stable_branch=="outer");
assert(symzero(h.value(1,2)-symexact("2/5"))=="proved");
assert(symzero(h.value(2,1)-1)=="proved");
assert(symzero(h.cycle_radii_squared(1)-symexact("1/8"))=="proved");
assert(symzero(h.cycle_radii_squared(2)-symexact("3/8"))=="proved");
mathdisplay(h.value);
