use_algebra("A_gamma",gamma=1);
% The exact rate -log(2) makes x(1)=1/2 and the initial tangent is one.
syms x t rate real;
symbolic_model decay_model=symode(rate*x,[x],t);
record flow=mpodesolve(decay_model,1,[0;1/2;1],options(
    parameters=options(rate="-log(2)"),digits=60,atol="1e-24",rtol="1e-24",tangent=1));
assert(flow.execution=="completed" && flow.evidence=="numerical_convergence");
assert(abs(evalf(vpa(flow.values(3,1)-symexact("1/2"),60)))<1e-18);
assert(abs(evalf(vpa(flow.tangent(3,1)-symexact("1/2"),60)))<1e-18);
assert(abs(evalf(vpa(flow.growth_rates(1,1)+symexact("log(2)"),60)))<1e-17);
mathdisplay(flow.t);
mathdisplay(flow.values);
mathdisplay(flow.tangent);
mathdisplay(flow.growth_rates);

% Binary64 cannot resolve this time interval around 10^30.
symbolic_model timed_model=symode(t-1e30,[x],t);
record near_time=mpodesolve(timed_model,0,[1e30;1e30+1e-12],options(
    digits=80,atol="1e-45",rtol="1e-35"));
assert(near_time.execution=="completed");
assert(abs(evalf(vpa(near_time.values(2,1)-symexact("5e-25"),80)))<1e-45);
mathdisplay(near_time.values);

% The ordered Pentarnion product uses exact structure constants during lowering.
ode product_flow(t,pentarnion q) { q'=i*j; }
record product=mpodesolve(product_flow,0*i,[0;1/2],options(
    digits=60,atol="1e-35",rtol="1e-30"));
assert(product.execution=="completed");
assert(abs(evalf(vpa(product.values(2,4)-symexact("sqrt(2)/4"),60)))<1e-45);
assert(abs(evalf(vpa(product.values(2,5)-symexact("sqrt(2)/4"),60)))<1e-45);
mathdisplay(product.values);
