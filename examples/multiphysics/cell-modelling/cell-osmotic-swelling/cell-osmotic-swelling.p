% Pentarnion Model Builder 1
% Osmotic driving and drag move the boundary of a cell in a finite bath.
record soma=cadsphere(0,0,0,5);
record grid=cadmesh(soma,1.2);
% A stretch-sensitive channel couples deformation to the membrane current.
record sol=mpcell(grid,"swelling",options(osmolyte_in=300,osmolyte_out=260,hydraulic=2e-11,modulus=30000,stretch_gain=20,duration=0.15,steps=60,frames=11));
assert(sol.metrics.volume_ratio>1 && sol.metrics.peak_strain>0);
assert(abs(sol.metrics.radius_ratio^3-sol.metrics.volume_ratio)<1e-10);
assert(sol.metrics.mass_error<1e-9 && sol.metrics.charge_error<1e-17);
display("Volume ratio and maximum strain",sol.metrics.volume_ratio,sol.metrics.peak_strain);
display("Mean gate and membrane voltage (V)",sol.metrics.gate_mean,sol.metrics.voltage_mean);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(field="displacement",coordinate=1,deformation_scale=1));
axis("equal");
figcamera(1,1,options(azimuth=-55,elevation=24));
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.08,0.22,0.52;0.16,0.52,0.72;0.92,0.96,0.98;0.96,0.58,0.29;0.70,0.15,0.10]));
xlabel("x (um)");
ylabel("y (um)");
zlabel("z (um)");
title("Displacement along x (um)");
subplot(1,2,2);
plot(1000*sol.times,sol.traces.relative_volume);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Volume / initial volume");
title("Osmotic water uptake");
