% Higher-order Lagrangian with explicit time.
syms x0 x1 x2 x3 x4 time_symbol real;
symbolic lagrangian=(x2^2-x1^2)/2+time_symbol*x0;
record timed=sympoly("variational_jets",lagrangian,[x0,x1,x2,x3,x4],
    options(time=time_symbol));
assert(timed.derivative_order==2 && timed.time_translation_invariant==0);
assert(symzero(timed.value(1)-x4-x2-time_symbol)=="proved");
assert(symzero(timed.momenta(1,1)+x1+x3)=="proved");
assert(symzero(timed.momenta(1,2)-x2)=="proved");
assert(symzero(timed.energy_identity_residual)=="proved");
mathdisplay(timed.value);

% Autonomous coupled coordinates and their exact conserved energy.
syms x y u v ax ay stiffness real;
symbolic coupled_model=(u^2+v^2-stiffness*(x-y)^2)/2;
record coupled=sympoly("variational_jets",coupled_model,[x,u,ax;y,v,ay],
    options(parameters=stiffness));
assert(coupled.coordinate_count==2 && coupled.time_translation_invariant==1);
assert(symzero(coupled.value(1)+ax+stiffness*(x-y))=="proved");
assert(symzero(coupled.value(2)+ay-stiffness*(x-y))=="proved");
assert(symzero(coupled.energy-(u^2+v^2+stiffness*(x-y)^2)/2)=="proved");
mathdisplay(coupled.energy);