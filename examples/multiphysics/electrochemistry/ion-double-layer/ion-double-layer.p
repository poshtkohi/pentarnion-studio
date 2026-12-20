% Pentarnion Model Builder 1
% A unit square displays the profile. The length option sets the physical scale.
record panel=cadrectangle(0,0,1,1);
record grid=cadmesh(panel,0.06);
% The first channel contacts a reservoir. The second has blocking walls.
record sol=mpions(grid,"double_layer",options(length=8e-8,bulk=1,zeta=-0.025,intervals=160));
record step_run=mpions(grid,"pnp",options(length=8e-8,bulk=1,voltage=0.05,duration=2e-6,steps=40));
assert(abs(sol.metrics.debye-9.61945811e-9)<1e-15);
assert(sol.metrics.wall_charge<0 && sol.metrics.balance<1e-8);
assert(step_run.metrics.balance<1e-8 && step_run.metrics.residual<1e-9);
assert(abs(step_run.metrics.wall_charge+step_run.metrics.right_charge)<1e-10);
display("Debye length (nm)",1e9*sol.metrics.debye);
display("Final left electrode charge (C/m^2)",step_run.metrics.wall_charge);

figure(1);
clf();
subplot(1,2,1);
plot(1e9*sol.traces.distance,sol.traces.positive_profile);
hold("on");
plot(1e9*sol.traces.distance,sol.traces.negative_profile);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Cations","Anions",options(location="northeast",font_size=9));
xlabel("Distance (nm)");
ylabel("Concentration (mol/m^3)");
title("Reservoir equilibrium");
subplot(1,2,2);
plot(1e6*step_run.times,1000*step_run.traces.wall_history);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (microseconds)");
ylabel("Left surface charge (mC/m^2)");
title("Charging between blocking electrodes");
