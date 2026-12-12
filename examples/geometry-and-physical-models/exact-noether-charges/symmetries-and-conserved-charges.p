% Free particle with explicit time. The Galilean variation changes L by D(q).
syms q v a time_symbol real;
record boost=sympoly("variational_jets",v^2/2,[q,v,a],
    options(time=time_symbol,generator=time_symbol,boundary=q));
assert(boost.noether_verified==1 && boost.noether_status=="proved");
assert(symzero(boost.noether_charge-(time_symbol*v-q))=="proved");
mathdisplay(boost.noether_charge);

% Rotations of an isotropic oscillator conserve its angular momentum.
syms x y u wy ax ay stiffness real;
symbolic energy_density=(u^2+wy^2-stiffness*(x^2+y^2))/2;
record rotation=sympoly("variational_jets",energy_density,[x,u,ax;y,wy,ay],
    options(parameters=stiffness,generator=[-y;x]));
assert(rotation.noether_verified==1);
assert(symzero(rotation.noether_charge-(x*wy-y*u))=="proved");
mathdisplay(rotation.noether_charge);

% Without the boundary term, the trial generator's defect is nonzero.
record trial=sympoly("variational_jets",v^2/2,[q,v,a],options(time=time_symbol,generator=time_symbol));
assert(trial.noether_status=="disproved" && trial.noether_verified==0);
assert(symzero(trial.noether_defect-v)=="proved");
mathdisplay(trial.noether_defect);
