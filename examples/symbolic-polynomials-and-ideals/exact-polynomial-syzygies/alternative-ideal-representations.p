syms x y real;
symbolic_matrix generators=[x^2;x*y;y^2];
record relations=sympoly("ideal_syzygies",generators,[x;y]);
assert(relations.critical_pairs_verified==3 && relations.generator_count==3);
symbolic_matrix residual=relations.value*generators;
assert(symzero(residual(1))=="proved" && symzero(residual(2))=="proved" && symzero(residual(3))=="proved");
mathdisplay(relations.value);

% Coefficient vectors differing by a relation represent the same polynomial.
symbolic_matrix representative=symexactmatrix("[1;1;0]");
symbolic_matrix alternative=representative+[relations.value(1,1);relations.value(1,2);relations.value(1,3)];
symbolic_matrix difference=[generators(1),generators(2),generators(3)]*(alternative-representative);
assert(symzero(difference(1))=="proved");
