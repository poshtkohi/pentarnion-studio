% Differentiate the constraint x=0 along the flow to obtain y^2=1.
syms x y a real;
record split=sympoly("differential_decompose",[y^2-1;0],[x;y],options(constraint=x));
assert(split.outcome=="decomposed" && split.complete==1 && split.component_count==2);
mathdisplay(split.value);

% A parameter is a constant of the derivation, so both x and a must vanish.
record parameter_branch=sympoly("differential_decompose",a,x,options(constraint=x,parameters=a));
assert(parameter_branch.complete==1 && parameter_branch.component_count==1);
mathdisplay(parameter_branch.value);

% The original rational input excludes x=-1 even when poles cancel.
record guards=sympoly("differential_decompose",(x-1)*(x+1)/(x+1),x,options(constraint=x^2-1));
assert(guards.component_count==1 && guards.discarded_count==1);
assert(symzero(guards.domain_factor-x-1)=="proved");
record excluded=sympoly("differential_decompose",(x-1)*(x+1)/(x+1),x,options(constraint=x^2-1,nonzero=x-1));
assert(excluded.outcome=="no_admissible_branch");

% A restricted closure budget gives an explicit partial result.
record limited=sympoly("differential_decompose",[y^2-1;0],[x;y],options(constraint=x,max_closure=0));
assert(limited.complete==0 && limited.unresolved_count==1);
