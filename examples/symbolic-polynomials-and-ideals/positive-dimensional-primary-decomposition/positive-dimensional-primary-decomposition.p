% Exact primary decomposition beyond monomial and triangular ideals.
syms x y z w real;

% A doubled quadratic cone united with an independent line. Both generators use
% the cone factor, but their ideal is not principal.
symbolic cone=x*y-z^2;
record mixed=sympoly("ideal_decompose",[x*cone^2;y*cone^2],[x;y;z]);
assert(mixed.complete==1 && mixed.component_count==2);
assert(mixed.decomposition_method=="factor_saturation_split");
mathdisplay(mixed.value);

% Cone over the twisted cubic, with no coordinate eliminable by a polynomial
% substitution in this order. An exact localized graph proves it is prime.
record twisted=sympoly("ideal_decompose",[x*z-y^2;x*w-y*z;y*w-z^2],[x;y;z;w]);
assert(twisted.complete==1 && twisted.component_count==1);
assert(twisted.decomposition_method=="localized_linear_chart");
mathdisplay(twisted.radical_components);

% A free coordinate extends two nonreduced algebraic components to cylinders.
record cylinders=sympoly("ideal_decompose",[(x^2-2)^2;(y^2-2)^2],[x;y;z]);
assert(cylinders.complete==1 && cylinders.component_count==2);
assert(cylinders.decomposition_method=="polynomial_extension");
assert(symzero(cylinders.component_lengths(1)-4)=="proved");
assert(symzero(cylinders.component_lengths(2)-4)=="proved");
mathdisplay(cylinders.value);