use_algebra("A_gamma",gamma=1);
syms x real;

% A midpoint remainder enclosure certifies the integral of x^2.
record area=sympoly("certify_integral",x^2,x,options(lower=0,upper=1,panels=128,tolerance="1/80000"));
assert(area.outcome=="enclosed" && area.evidence=="interval_certified");
assert(area.panels_certified==128 && area.midpoint_panels==128);
assert(symtruth(sympredicate("le",area.value(1)-symexact("1/3")))=="true");
assert(symtruth(sympredicate("ge",area.value(2)-symexact("1/3")))=="true");
mathdisplay(area.value);

% The original denominator guard prevents a certificate across the pole.
record pole=sympoly("certify_integral",1/x,x,options(lower=-1,upper=1,panels=32));
assert(pole.outcome=="inconclusive" && pole.has_value==0);
display(pole.diagnostic);
