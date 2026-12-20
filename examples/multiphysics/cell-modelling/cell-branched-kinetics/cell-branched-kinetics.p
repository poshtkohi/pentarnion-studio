% Pentarnion Model Builder 1
% Unite a soma and a forked process. All lengths are in micrometres.
record soma=cadsphere(0,0,0,4);
record neck=cadcylinder(0,0,2,1.25,6);
record tip=cadcone(0,0,7,1,0.6,6);
record left_arm=cadrotate(tip,0,0,7,0,1,0,-0.75);
record right_arm=cadrotate(tip,0,0,7,0,1,0,0.75);
record stalk=cadunion(soma,neck);
record fork=cadunion(stalk,left_arm);
record body=cadunion(fork,right_arm);
record grid=cadmesh(body,0.95);
% A local gate on each exterior face responds to its own voltage.
record sol=mpcell(grid,"branched",options(heterogeneity=0.6,bath_ratio=5,gradient=0.2,duration=0.05,steps=60,frames=11));
assert(sol.metrics.gate_min>0 && sol.metrics.gate_max<1 && sol.metrics.gate_max-sol.metrics.gate_min>0.001);
assert(sol.metrics.mass_error<1e-9 && sol.metrics.voltage_mean>-0.065);
display("Minimum and maximum face open fractions",sol.metrics.gate_min,sol.metrics.gate_max);
display("Charge defect (C)",sol.metrics.charge_error);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(field="gate"));
axis("equal");
figcamera(1,1,options(azimuth=-12,elevation=10));
plotstyle(options(context_visible=false,legend_visible=false,
    color_limits=[sol.metrics.gate_min,sol.metrics.gate_max],
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53]));
xlabel("x (um)");
ylabel("y (um)");
zlabel("z (um)");
title("Membrane open fraction");
subplot(1,2,2);
plot(1000*sol.times,1000*sol.traces.membrane_voltage);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Voltage (mV)");
title("Mean membrane voltage");
