% A nonreduced four-point ideal with two rational primary components.
syms x y z real;
record system_parts=sympoly("ideal_decompose",[(x^2-2)^2;y^2-2],[x;y]);
assert(system_parts.complete==1 && system_parts.component_count==2);
assert(system_parts.quotient_dimension==8 && system_parts.radical_dimension==4);
assert(symzero(system_parts.component_lengths(1)-2)=="proved");
assert(symzero(system_parts.component_lengths(2)-2)=="proved");
assert(symzero(system_parts.projectors(1)+system_parts.projectors(2)-1)=="proved");
mathdisplay(system_parts.value);
mathdisplay(system_parts.radical_components);

% The monomial ideal has two coordinate components and one embedded component.
record monomial_parts=sympoly("ideal_decompose",[x^2*y;x*y^2],[x;y;z]);
assert(monomial_parts.complete==1 && monomial_parts.component_count==3);
mathdisplay(monomial_parts.value);

% A triangular relation lifts two primary curves from the free coordinates.
record curves=sympoly("ideal_decompose",[x-y^2;(y-z)^2*(y+1)],[x;y;z]);
assert(curves.complete==1 && curves.component_count==2);
assert(curves.decomposition_method=="triangular_coordinate_substitution");
mathdisplay(curves.value);

% Limit the search to projections with colliding point coordinates.
record limited=sympoly("ideal_decompose",[x^2-2;y^2-2],[x;y],options(max_trials=2));
assert(limited.complete==0 && limited.outcome=="separating_form_limit");
display(limited.outcome);
