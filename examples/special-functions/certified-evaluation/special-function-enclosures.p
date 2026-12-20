clc;
clear;

% The result rectangle contains Gamma(5)=24. Inputs are exact rational boxes.
symbolic_matrix point=symexactmatrix("[5,5;0,0]");
record factorial=symadvanced("special_function_enclosure",point,
    options(function="gamma",bits=192));
assert(factorial.outcome=="enclosed");
assert(factorial.evidence=="interval_certified");
assert(symtruth(sympredicate("le",factorial.value(1,1)-24))=="true");
assert(symtruth(sympredicate("ge",factorial.value(1,2)-24))=="true");
display("Gamma enclosure:",factorial.text);

% The second derivative of J_0 is -1/2 at zero.
symbolic_matrix zero=symexactmatrix("[0,0;0,0]");
symbolic_matrix order=symexactmatrix("[0,0,0,0]");
record bessel=symadvanced("special_function_enclosure",zero,
    options(function="bessel_j",parameters=order,order=2,bits=192));
assert(bessel.outcome=="enclosed");
assert(symtruth(sympredicate("le",bessel.value(1,1)-symexact("-1/2")))=="true");
assert(symtruth(sympredicate("ge",bessel.value(1,2)-symexact("-1/2")))=="true");
display("Bessel second derivative enclosure:",bessel.text);

% Exact normalized hypergeometric Taylor coefficients are separate evidence.
record series=symadvanced("hypergeometric_series",[1,1,1],[2,2],options(order=5));
assert(series.has_value==1);
assert(series.verification=="exact_residual_verified");
assert(symzero(series.value(3,1)-symexact("1/9"))=="proved");
mathdisplay(series.value);
