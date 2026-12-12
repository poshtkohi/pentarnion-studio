% Certify a nonlinear quadratic IVP, plus a deliberately limited run.
syms x real;
record flow=sympoly("certify_nonlinear_flow",x^2,x,options(initial=1,time="1/2"));
assert(flow.evidence=="interval_certified" && flow.certified_time=="1/2");
assert(symtruth(sympredicate("le",flow.value(1,1)-2))=="true");
assert(symtruth(sympredicate("ge",flow.value(1,2)-2))=="true");
mathdisplay(flow.value);

record limited=sympoly("certify_nonlinear_flow",x^2,x,options(initial=1,time="1/2",max_steps=2));
assert(limited.outcome=="inconclusive" && limited.certified_time=="1/16");
assert(limited.evidence=="interval_certified_prefix" && limited.has_value==0);

% Use two exact rational initial bounds and an explicitly time-dependent rate.
syms t real;
symbolic_matrix seed=symexactmatrix("[1,5/4]");
record driven=sympoly("certify_nonlinear_flow",t*x^2,[x;t],options(initial=seed,t0=1,time="1/4",non_autonomous=1,pieces=32));
assert(driven.evidence=="interval_certified" && driven.certified_time=="5/4");
assert(symtruth(sympredicate("le",23*driven.value(1,1)-32))=="true");
assert(symtruth(sympredicate("ge",83*driven.value(1,2)-160))=="true");
mathdisplay(driven.value);
