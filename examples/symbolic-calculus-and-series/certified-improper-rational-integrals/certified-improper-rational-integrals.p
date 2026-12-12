% Compactify the rational tail before certifying the entire integral.
syms x real;
record area=sympoly("certify_improper_integral",1/(1+x^2),x,
    options(lower=0,panels=512,tolerance="1/10000"));
assert(area.outcome=="enclosed" && area.evidence=="interval_certified");
real lo=evalf(area.value(1,1));
real hi=evalf(area.value(2,1));
real reference=evalf(symexact("pi"))/2;
assert(lo<reference && reference<hi && hi-lo<.0001);
record elementary=sympoly("certify_improper_integral",(x+2)/(x+1)^3,x,options(lower=0));
assert(elementary.outcome=="enclosed");
assert(evalf(elementary.value(1,1))<=1.5 && evalf(elementary.value(2,1))>=1.5);

record divergent=sympoly("certify_improper_integral",-1/(1+x),x,options(lower=0));
assert(divergent.outcome=="divergent_negative" && divergent.has_value==0);
record pole=sympoly("certify_improper_integral",1/(x-1)^2,x,options(lower=0));
assert(pole.outcome=="domain_pole_or_exclusion" && pole.has_value==0);
mathdisplay(area.value);
