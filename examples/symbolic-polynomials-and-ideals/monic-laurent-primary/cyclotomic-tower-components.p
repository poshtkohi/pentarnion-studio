syms x y t u real;
% The generic degree over Q(t) is 36. The ratio y/x has order dividing six.
record repeated=sympoly("ideal_decompose",[x^6-t^7;y^6-t^7],[x;y;t]);
assert(repeated.complete==1 && repeated.component_count==4);
assert(repeated.decomposition_method=="monic_laurent_cyclic_torsion");
mathdisplay(repeated.value);
mathdisplay(repeated.radical_components);

% Equal degrees can give a torsion-free lattice when the base is independent.
record independent=sympoly("ideal_decompose",[x^2-t^3;y^2-u^3],[x;y;t;u]);
assert(independent.complete==1 && independent.component_count==1);
assert(independent.decomposition_method=="monic_laurent_tower_prime");
mathdisplay(independent.value);
