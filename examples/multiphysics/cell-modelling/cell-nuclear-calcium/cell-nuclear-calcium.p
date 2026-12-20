% Pentarnion Model Builder 1
% Geometry in micrometres. Fragmentation preserves a shared nuclear envelope.
record soma=cadsphere(0,0,0,5);
record core=cadsphere(0,0,0,2);
record compartments=cadfragment(soma,core);
record grid=cadmesh(compartments,1);
% Begin with a concentration gradient in the cytoplasm and a depleted nucleus.
record sol=mpcell(grid,"nucleus",options(initial=1,gradient=0.4,nuclear_initial=0.1,permeability=1e-5,duration=0.05,steps=60,frames=11));
assert(sol.metrics.mass_error<1e-9 && sol.metrics.envelope_area>0);
assert(sol.metrics.nucleus_mean>0.1 && sol.metrics.nucleus_mean<sol.metrics.cytoplasm_mean);
assert(sol.metrics.final_range<sol.metrics.initial_range);
display("Relative solute drift",sol.metrics.mass_error);
display("Nuclear mean (mol/m^3)",sol.metrics.nucleus_mean);

figure(1);
clf();
subplot(1,2,1);
% The exterior alone hides the compartment boundary. Cut through the centre.
mpslice(sol,options(field="concentration",plane="xy",position=0,planar=true));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53]));
xlabel("x (um)");
ylabel("y (um)");
title("Calcium at z = 0 (mol/m^3)");
subplot(1,2,2);
plot(1000*sol.times,sol.traces.cytoplasm);
hold("on");
plot(1000*sol.times,sol.traces.nucleus);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Cytoplasm","Nucleus",options(position=[0.18,0.40],font_size=9));
xlabel("Time (ms)");
ylabel("Mean (mol/m^3)");
title("Nuclear exchange");
