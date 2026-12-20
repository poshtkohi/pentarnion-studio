% Pentarnion Model Builder 1
% The smaller solid is the cell. The surrounding shell is a resolved bath.
record medium=cadsphere(0,0,0,7);
record soma=cadsphere(0,0,0,5);
record compartments=cadfragment(medium,soma);
record grid=cadmesh(compartments,1.4);
% Charge balance determines the bulk potentials and the membrane voltage.
record sol=mpcell(grid,"coupled",options(initial=10,bath_initial=20,conductance=1,capacitance=0.01,steps=60,frames=11));
assert(sol.metrics.mass_error<1e-9 && sol.metrics.charge_error<1e-17);
assert(sol.metrics.voltage_mean>-0.065 && sol.metrics.bath_mean>sol.metrics.cytoplasm_mean);
display("Final mean membrane voltage (mV)",1000*sol.metrics.voltage_mean);
display("Relative mass error and charge defect (C)",sol.metrics.mass_error,sol.metrics.charge_error);

figure(1);
clf();
subplot(1,2,1);
% The exterior alone hides the compartment boundary. Cut through the centre.
mpslice(sol,options(field="voltage",plane="xy",position=0,planar=true));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53]));
xlabel("x (um)");
ylabel("y (um)");
title("Potential at z = 0 (V)");
subplot(1,2,2);
plot(1000*sol.times,1000*sol.traces.membrane_voltage);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Voltage (mV)");
title("Transmembrane response");
