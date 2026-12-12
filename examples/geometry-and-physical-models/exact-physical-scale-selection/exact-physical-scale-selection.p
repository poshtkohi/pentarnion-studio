% Pick exact length and velocity anchors, then use the derived time scale.
symbolic_matrix D=symexactmatrix("[1,1,0,0;0,-1,1,-1]");
record scales=symadvanced("dimension_scales",D,options(anchors=symexact([1;2]),anchor_scales=symexact([3;2])));
assert(scales.outcome=="exact_rational_scales" && scales.dimension_rank==2);
assert(symtruth(sympredicate("eq",2*scales.value(3)-3))=="true");
assert(symtruth(sympredicate("eq",scales.value(3)*scales.reciprocal_scales(3)-1))=="true");
mathdisplay(scales.value);

% In these scales, the logistic rate is x(1-x).
syms x real;
record reduced=sympoly("nondimensional_ode",(2/3)*x*(1-x/3),x,options(state_scales=scales.value(1),time_scale=scales.value(3),initial_state=1));
assert(reduced.evidence=="exact_inverse_checked");
assert(symtruth(sympredicate("eq",reduced.value(1)-x+x^2))=="true");
assert(symtruth(sympredicate("eq",3*reduced.initial_state(1)-1))=="true");
mathdisplay(reduced.value);
