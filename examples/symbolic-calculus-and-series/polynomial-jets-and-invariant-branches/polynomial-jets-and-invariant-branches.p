% Exact jet normal forms and invariant branches for polynomial systems.
syms x u a y v b t p real;
record normal=sympoly("differential_normal_form",y-x^2,[x,u,a;y,v,b],
    options(query=[v-2*x*u;b-2*u^2-2*x*a;u],ranking="orderly"));
assert(normal.execution=="completed" && normal.jet_order==2 && normal.prolonged_count==3);
assert(symzero(normal.value(1))=="proved" && symzero(normal.value(2))=="proved");
assert(symzero(normal.value(3)-u)=="proved");
mathdisplay(normal.value);

% The explicit clock advances and the parameter stays constant.
record clock=sympoly("differential_normal_form",x-p*t^2,[x,u,a],
    options(time=t,parameters=p,query=a-2*p));
assert(symzero(clock.value(1))=="proved");

% The velocity equation is nonlinear: the determinant is zero exactly at u=0.
record implicit=sympoly("dae_jet_decompose",u^2-x,[x,u,a],options(keep_order=0));
assert(implicit.execution=="completed" && implicit.component_count==2 && implicit.unsaturated_count==0);
display(implicit.components);

% Differentiating x=0 in the coupled system yields the hidden constraint y=0.
record hidden=sympoly("dae_jet_decompose",[u-y;x],[x,u,a;y,v,b]);
assert(hidden.execution=="completed" && hidden.prolonged_count==5 && hidden.component_count==1);
mathdisplay(hidden.value);

% No hypersurface is supplied. The degree-two search finds x^2-y=0.
record branches=sympoly("discover_invariant_branches",[1;2*x],[x;y]);
assert(branches.execution=="completed" && branches.component_count==1);
assert(symzero(branches.value(1)-(x^2-y))=="proved");
mathdisplay(branches.value);
