syms x u t real;

% The regular branch has x'=1. At x=0 there is also a persistent equilibrium.
record strata=sympoly("dae_decompose",x*(u-1),x,options(velocities=u));
assert(strata.complete==1 && strata.regular_component_count==1);
assert(strata.singular_component_count==2 && strata.component_count==3);
assert(strata.singular_status=="resolved_by_stratification");
mathdisplay(strata.value);

% An open domain guard excludes the stationary singular jet u=0.
record selected=sympoly("dae_decompose",x*(u-1),x,options(velocities=u,nonzero=u));
assert(selected.complete==1 && selected.singular_component_count==1);
mathdisplay(selected.value);

% The singular t=0 jet can have a smooth crossing outside the polynomial test.
record outside=sympoly("dae_decompose",u^2-t^2*(t+1),x,options(velocities=u,time=t));
assert(outside.complete==0 && outside.singular_status=="unresolved");
display(outside.singular_status);
