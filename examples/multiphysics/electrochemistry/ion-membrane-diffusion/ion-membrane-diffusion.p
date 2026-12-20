% Pentarnion Model Builder 1
% A unit square displays the profile. The length option sets the physical scale.
record panel=cadrectangle(0,0,1,1);
record grid=cadmesh(panel,0.06);
% Two electroneutral baths meet at a membrane halfway along a 10 micrometre path.
record sol=mpions(grid,"diffusion",options(left=100,right=10,length=1e-5,d_plus=2e-9,d_minus=1e-9,permeability_plus=2e-4,permeability_minus=2e-5));
% The salt transport resistance is the sum of the bath and membrane terms.
real resistance=1e-5/sol.metrics.ambipolar+0.5*(1/2e-4+1/2e-5);
assert(abs(sol.metrics.flux-90/resistance)<1e-12);
assert(abs(sol.metrics.current)<1e-8 && sol.metrics.balance<1e-10);
assert(sol.metrics.jump>0 && sol.metrics.jump<sol.metrics.voltage);
display("Salt flux (mol/m^2/s)",sol.metrics.flux);
display("Membrane potential jump (mV)",1000*sol.metrics.jump);

figure(1);
clf();
subplot(1,2,1);
plot(1e6*sol.traces.distance,sol.traces.positive_profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Distance (micrometres)");
ylabel("Concentration (mol/m^3)");
title("Salt on both sides of the membrane");
subplot(1,2,2);
plot(1e6*sol.traces.distance,1000*sol.traces.potential_profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Distance (micrometres)");
ylabel("Potential (mV)");
title("Open-circuit diffusion potential");
