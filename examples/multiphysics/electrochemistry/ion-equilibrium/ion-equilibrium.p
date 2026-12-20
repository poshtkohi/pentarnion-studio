% Pentarnion Model Builder 1
% A unit square displays the profile. The length option sets the physical scale.
record panel=cadrectangle(0,0,1,1);
record grid=cadmesh(panel,0.06);
% At 298.15 K a tenfold change for a monovalent cation gives 59.159 mV.
record sol=mpions(grid,"nernst",options(left=100,right=10,temperature=298.15,valence=1,length=1e-5));
real expected=8.31446261815324*298.15*log(10)/96485.33212;
assert(abs(sol.metrics.voltage-expected)<1e-12);
assert(abs(sol.metrics.current)<1e-8 && sol.metrics.balance<1e-10);
display("Equilibrium potential (mV)",1000*sol.metrics.equilibrium);
display("Current density (A/m^2)",sol.metrics.current);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol.solutions.potential);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("Normalised position");
ylabel("Transverse coordinate");
title("Equilibrium potential (V)");
subplot(1,2,2);
plot(1e6*sol.traces.distance,sol.traces.positive_profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Distance (micrometres)");
ylabel("Concentration (mol/m^3)");
title("Cation profile at zero current");
