syms x y t a b real;
% Prime without constructing the 1,591-dimensional generic quotient.
record curve=sympoly("ideal_decompose",[x^37-t^41;y^43-t^47],[x;y;t]);
assert(curve.complete==1 && curve.component_count==1);
assert(curve.decomposition_method=="monic_toric_tower_prime");
mathdisplay(curve.radical_components);

% The primitive exponent condition can use several base coordinates.
record surface=sympoly("ideal_decompose",[x^4-a^2*b;y^3-a^2*b^3],[x;y;a;b]);
assert(surface.complete==1 && surface.component_count==1);
assert(surface.decomposition_method=="monic_toric_tower_prime");
mathdisplay(surface.value);
