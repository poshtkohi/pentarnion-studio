% Pentarnion Model Builder 1
record patch_domain=cadrectangle(0,0,1,1);
record grid=cadmesh(patch_domain,0.24);
% Step the voltage from -65 to -20 mV and double channel density across x.
record sol=mpmembrane(grid,"voltage_clamp",options(command=-20,onset=1,offset=6,density_gradient=1,duration=10,dt=0.01));
% At 0.01 ms intervals, sample 101 is the rising edge and 601 the falling edge.
matrix charge=sol.traces.capacitive_current;
assert(abs(charge(101)*0.01-45)<1e-8 && abs(charge(601)*0.01+45)<1e-8);
assert(abs(sol.metrics.peak_voltage+20)<1e-8 && abs(sol.metrics.final_voltage+65)<1e-8);
matrix min_na=min(sol.traces.sodium_current);
matrix max_k=max(sol.traces.potassium_current);
assert(min_na(1)<-1000 && max_k(1)>700);
display("Peak absolute ionic current (uA/cm^2)",sol.metrics.peak_current);

figure(1);
clf();
subplot(1,2,1);
plot(sol.traces.time_ms,sol.traces.voltage);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Command (mV)");
title("Voltage step");
subplot(1,2,2);
plot(sol.traces.time_ms,sol.traces.sodium_current);
hold("on");
plot(sol.traces.time_ms,sol.traces.potassium_current);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Sodium","Potassium",options(location="southeast",font_size=9));
xlabel("Time (ms)");
ylabel("Current (uA/cm^2)");
title("Ionic response at the left edge");
