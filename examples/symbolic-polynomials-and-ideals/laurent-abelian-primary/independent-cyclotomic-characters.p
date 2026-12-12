syms x y z t real;

% Nine characters split into one rational and four quadratic orbits.
record cubic=sympoly("ideal_decompose",[x^3-t^4;y^3-t^4;z^3-t^4],[x;y;z;t]);
assert(cubic.complete==1 && cubic.component_count==5);
assert(cubic.decomposition_method=="monic_laurent_abelian_torsion");
display("Number of rational prime components",cubic.component_count);
mathdisplay(cubic.radical_components);

% The character group has unequal invariant factors 2 and 4.
record unequal=sympoly("ideal_decompose",[x^4-t^5;y^2-t^5;z^4-t^5],[x;y;z;t]);
assert(unequal.complete==1 && unequal.component_count==6);
assert(unequal.decomposition_method=="monic_laurent_abelian_torsion");
display("Rational primes of the mixed-order tower",unequal.component_count);
