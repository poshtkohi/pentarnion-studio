% Pentarnion Model Builder 1
% A unit square displays the profile. The length option sets the physical scale.
record panel=cadrectangle(0,0,1,1);
record grid=cadmesh(panel,0.06);
% Parallel no-slip walls at -25 mV, separated by 200 nm.
record sol=mpions(grid,"electroosmosis",options(zeta=-0.025,field=1000,viscosity=0.001,length=2e-7,pressure_gradient=0));
% In the wide-slit limit the centre speed approaches -epsilon*zeta*E/mu.
real slip=6.95e-10*0.025*1000/0.001;
assert(abs(sol.metrics.peak_velocity-slip)<0.001*slip);
assert(sol.metrics.mean_velocity>0 && sol.metrics.mean_velocity<sol.metrics.peak_velocity);
assert(sol.metrics.current>0 && sol.metrics.balance<1e-8);
display("Mean speed (micrometres/s)",1e6*sol.metrics.mean_velocity);
display("Axial current density (A/m^2)",sol.metrics.current);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol.solutions.velocity);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("Axial coordinate");
ylabel("Normalised gap");
title("Axial velocity (m/s)");
subplot(1,2,2);
plot(1e9*sol.traces.distance,1e6*sol.traces.velocity_profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Distance across slit (nm)");
ylabel("Velocity (micrometres/s)");
title("No slip at both walls");
