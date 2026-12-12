use_algebra("A_gamma",gamma=1);
syms x y g real;
record positive=sympoly("ramified_series",(y-x)^2-2*x^3*(1+x),[x;y],
    options(auto_refine=1,leading=1,generator=g,branch=2,terms=5));
assert(positive.outcome=="verified" && positive.branch_count==2 && positive.unresolved_count==0);
assert(positive.valuation==2 && positive.ramification==2 && positive.field_degree==2);
assert(symzero(positive.field_polynomial-(g^2-2))=="proved");
assert(symzero(positive.value(1)-1)=="proved");
assert(symzero(positive.value(2)-g)=="proved");
assert(symzero(positive.value(4)-g/2)=="proved");
assert(symtruth(sympredicate("gt",positive.field_isolator(1)-1))=="true");
assert(symtruth(sympredicate("lt",positive.field_isolator(2)-2))=="true");
% Coefficients are in Q(g), where the isolator selects the positive root.
mathdisplay(positive.field_polynomial);
mathdisplay(positive.field_isolator);
mathdisplay(positive.value);

record exact=sympoly("ramified_series",(y-x)^2,[x;y],options(auto_refine=1,generator=g));
assert(exact.outcome=="verified" && exact.exact_branch==1 && exact.branch_count==1);
assert(symzero(exact.value(1)-1)=="proved");
record limited=sympoly("ramified_series",(y-x)^2-x^3,[x;y],options(auto_refine=1,generator=g,max_depth=0));
assert(limited.outcome=="branch_unresolved" && limited.unresolved_count==1);
