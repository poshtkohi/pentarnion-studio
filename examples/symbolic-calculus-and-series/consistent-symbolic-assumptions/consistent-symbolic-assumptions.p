% Principal square-root branches and independent replacement domains.
syms x real;

symbolic principal = sqrt(x^2);
assert(symnumeric(principal,options(x=-3))==3);

symbolic upper_branch = assume(principal,2*x-1/3,"positive");
symbolic lower_branch = assume(principal,x+1/2,"nonpositive");
assert(symzero(upper_branch-x)=="proved");
assert(symzero(lower_branch+x)=="proved");
mathdisplay(upper_branch);
mathdisplay(lower_branch);

% A singleton created by exact rational bounds gives a zero certificate.
symbolic singleton = assume(x-1,2*x-2,"zero");
assert(symzero(singleton)=="proved");
mathdisplay(singleton);

% Cancellation retains the original exclusion x = 1.
record normalized=sympoly("normalize",(x^2-1)/(x-1),x);
symbolic cancelled=normalized.value;
assert(symzero(cancelled-x-1)=="proved");
mathdisplay(cancelled);

% The assumption x > 0 belongs to the actual argument, x + 2.
symbolic actual=assume(x+2,x,"positive");
symbolic specialized=symsubs(x^2,x,actual);
assert(symnumeric(specialized,options(x=1))==9);
mathdisplay(specialized);
