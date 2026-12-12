syms x real;

% Certify the entire image over a declared exact input box.
record reciprocal=sympoly("certify_range",1/x,x,options(lower=symexact("1"),upper=symexact("2"),bits=160));
assert(reciprocal.evidence=="interval_certified" && reciprocal.has_value==1);
assert(symnumeric(reciprocal.value(1,1))<=1/2 && symnumeric(reciprocal.value(2,1))>=1);
mathdisplay(reciprocal);

% Bounded arithmetic keeps the hole removed by rational cancellation.
record hole=sympoly("certify_range",x/x,x,options(lower=symexact("-1"),upper=symexact("1")));
assert(hole.execution=="partial" && hole.has_value==0 && hole.verification=="unchecked");
display(hole.diagnostic);

record sine_peak=sympoly("certify_range",sin(pi*x/2),x,options(lower=symexact("1"),upper=symexact("1"),bits=160));
assert(sine_peak.evidence=="interval_certified");
mathdisplay(sine_peak);
