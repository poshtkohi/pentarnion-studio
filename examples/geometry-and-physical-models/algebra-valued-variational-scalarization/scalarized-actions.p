% Apply two different real linear functionals to the same quaternion density.
algebra H = builtin_algebra("quaternion");
syms q v a real;
element<H> J = symexact("1")*H.j;
element<H> K = symexact("1")*H.k;
element<H> density = ((v^2-q^2)/2)*H.one + ((v^2-4*q^2)/2)*(J*K);
symbolic_matrix coordinates = symcomponents(density);
symbolic_matrix weights = symexactmatrix("[1,0,0,0;0,1,0,0]");
symbolic_matrix scalar_densities = weights*coordinates;
assert(symzero(scalar_densities(1,1)-(v^2-q^2)/2)=="proved");
assert(symzero(scalar_densities(2,1)-(v^2-4*q^2)/2)=="proved");

record scalar_part = sympoly("variational_jets",scalar_densities(1,1),[q,v,a]);
record i_part = sympoly("variational_jets",scalar_densities(2,1),[q,v,a]);
assert(scalar_part.has_value==1 && i_part.has_value==1);
assert(symzero(scalar_part.value(1)+a+q)=="proved");
assert(symzero(i_part.value(1)+a+4*q)=="proved");
assert(symzero(scalar_part.energy-(v^2+q^2)/2)=="proved");
assert(symzero(i_part.energy-(v^2+4*q^2)/2)=="proved");
assert(symzero(scalar_part.energy_identity_residual)=="proved");
assert(symzero(i_part.energy_identity_residual)=="proved");
mathdisplay(scalar_part.value);
mathdisplay(i_part.value);

% Projection to the e7 coordinate preserves a bracket-sensitive sign.
algebra O = builtin_algebra("octonion");
element<O> E1 = symexact("1")*O.e1;
element<O> E2 = symexact("1")*O.e2;
element<O> E4 = symexact("1")*O.e4;
symbolic polynomial = (v^2-q^2)/2;
element<O> left_density = polynomial*((E1*E2)*E4);
element<O> right_density = polynomial*(E1*(E2*E4));
symbolic_matrix pick_e7 = symexactmatrix("[0,0,0,0,0,0,0,1]");
symbolic_matrix select_left = pick_e7*symcomponents(left_density);
symbolic_matrix select_right = pick_e7*symcomponents(right_density);
assert(symzero(select_left(1,1)+polynomial)=="proved");
assert(symzero(select_right(1,1)-polynomial)=="proved");
record left_variation = sympoly("variational_jets",select_left(1,1),[q,v,a]);
record right_variation = sympoly("variational_jets",select_right(1,1),[q,v,a]);
assert(symzero(left_variation.value(1)-(a+q))=="proved");
assert(symzero(right_variation.value(1)+(a+q))=="proved");
mathdisplay(left_variation.value);
mathdisplay(right_variation.value);
