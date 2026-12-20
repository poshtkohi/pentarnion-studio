% Pentarnion Model Builder 1
record patch_domain=cadrectangle(0,0,1,1);
record grid=cadmesh(patch_domain,0.24);
% Each mesh node is a separate membrane patch. Capacitance doubles across x.
record sol=mpmembrane(grid,"passive",options(current=1,cm=1,cm_gradient=1,g_leak=0.1,e_leak=-65,duration=10,dt=0.01));
% The two end patches have RC time constants of 10 and 20 ms.
real fast=-65+10*(1-exp(-1));
real slow=-65+10*(1-exp(-0.5));
matrix voltage=sol.solutions.voltage.values;
matrix highest=max(voltage);
matrix lowest=min(voltage);
assert(abs(highest(1)-fast)<1e-8 && abs(lowest(1)-slow)<1e-8);
assert(abs(sol.metrics.final_voltage-fast)<1e-8 && sol.metrics.balance_error<1e-8);
display("Fast and slow patches at 10 ms (mV)",max(voltage),min(voltage));

figure(1);
clf();
subplot(1,2,1);
plot(sol.traces.time_ms,sol.traces.voltage);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Voltage (mV)");
title("Charging at the left edge");
subplot(1,2,2);
plot(sol.traces.time_ms,sol.traces.ionic_current);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Leak current (uA/cm^2)");
title("Outward leak current");
